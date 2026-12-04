#ifndef TB_EVENTS_EVENT_HPP
#define TB_EVENTS_EVENT_HPP

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tb::events
{

enum class Category
{
	Application,
	User
};

class Event
{
public:
	virtual ~Event() = default;
	mutable bool Handled = false;
};

template<class Ev>
using SubListener = std::function<void(const Ev&)>;

namespace detail
{
using ListenerId = std::uint64_t;

struct DispatcherState;

struct ScopeEntry
{
	std::type_index typeIndex;
	ListenerId id;
};

struct ScopeNode
{
	explicit ScopeNode(std::weak_ptr<DispatcherState> dispatcherState)
		: state(std::move(dispatcherState))
	{
	}

	std::weak_ptr<DispatcherState> state;
	std::atomic<bool> active{ true };
	std::vector<ScopeEntry> entries;
	std::vector<std::weak_ptr<ScopeNode>> children;
};

struct SubListenerData
{
	ListenerId id;
	int priority;
	bool isScoped;
	std::weak_ptr<ScopeNode> scopeNode;
	SubListener<Event> listener;
};

struct DispatcherState
{
	std::mutex listenersMutex;
	std::unordered_map<std::type_index, std::vector<SubListenerData>> listeners;
	ListenerId nextId = 0;

	std::mutex queueMutex;
	std::vector<std::unique_ptr<Event>> eventsQueue;
};

template<class Ev>
ListenerId RegisterListenerLocked(
	DispatcherState& state,
	std::weak_ptr<ScopeNode> scopeNode,
	bool isScoped,
	SubListener<Ev> listener,
	int priority)
{
	const ListenerId id = ++state.nextId;
	auto& evListeners = state.listeners[std::type_index(typeid(Ev))];

	evListeners.push_back({
		id,
		priority,
		isScoped,
		std::move(scopeNode),
		[listener = std::move(listener)](const Event& ev) {
			listener(static_cast<const Ev&>(ev));
		}
		});

	std::ranges::stable_sort(evListeners, std::greater{}, &SubListenerData::priority);
	return id;
}

inline void DeactivateNodeLocked(DispatcherState& state, ScopeNode& node)
{
	if (!node.active.exchange(false, std::memory_order_acq_rel))
	{
		return;
	}

	for (const auto& [typeIdx, id] : node.entries)
	{
		auto it = state.listeners.find(typeIdx);
		if (it != state.listeners.end())
		{
			std::erase_if(it->second, [id](const SubListenerData& data) {
				return data.id == id;
				});
		}
	}
	node.entries.clear();

	for (const auto& weakChild : node.children)
	{
		if (auto child = weakChild.lock())
		{
			DeactivateNodeLocked(state, *child);
		}
	}
	node.children.clear();
}
} // namespace detail

class EventScope
{
public:
	EventScope() = default;

	EventScope(const EventScope&) = delete;
	EventScope& operator=(const EventScope&) = delete;

	EventScope(EventScope&&) noexcept = default;

	EventScope& operator=(EventScope&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			m_node = std::move(other.m_node);
		}
		return *this;
	}

	~EventScope()
	{
		Reset();
	}

	[[nodiscard]] EventScope GenScope()
	{
		if (!m_node)
		{
			return {};
		}

		auto state = m_node->state.lock();
		if (!state)
		{
			return {};
		}

		std::scoped_lock lock(state->listenersMutex);
		if (!m_node->active.load(std::memory_order_acquire))
		{
			return {};
		}

		std::erase_if(m_node->children, [](const std::weak_ptr<detail::ScopeNode>& w) {
			return w.expired();
			});

		auto childNode = std::make_shared<detail::ScopeNode>(m_node->state);
		m_node->children.push_back(childNode);
		return EventScope(std::move(childNode));
	}

	template<class Ev>
	void ListenOn(SubListener<Ev> listener, int priority = 0)
	{
		static_assert(std::is_base_of_v<Event, Ev>, "Ev must derive from Event.");

		if (!m_node)
		{
			return;
		}

		auto state = m_node->state.lock();
		if (!state)
		{
			return;
		}

		std::scoped_lock lock(state->listenersMutex);
		if (!m_node->active.load(std::memory_order_acquire))
		{
			return;
		}

		const auto id = detail::RegisterListenerLocked<Ev>(
			*state,
			m_node,
			true,
			std::move(listener),
			priority
		);

		m_node->entries.push_back({ std::type_index(typeid(Ev)), id });
	}

	// Posts an event to the central Dispatcher queue if this scope is still active.
	template<class Ev>
	void Post(std::unique_ptr<Ev> ev)
	{
		static_assert(std::is_base_of_v<Event, Ev>, "Ev must derive from Event.");

		if (!IsActive() || !ev)
		{
			return;
		}

		if (auto state = m_node->state.lock())
		{
			std::scoped_lock lock(state->queueMutex);
			state->eventsQueue.push_back(std::move(ev));
		}
	}

	void Reset() noexcept
	{
		if (!m_node)
		{
			return;
		}

		auto node = std::move(m_node);
		if (auto state = node->state.lock())
		{
			std::scoped_lock lock(state->listenersMutex);
			detail::DeactivateNodeLocked(*state, *node);
		}
	}

	[[nodiscard]] bool IsActive() const noexcept
	{
		return m_node && m_node->active.load(std::memory_order_acquire);
	}

private:
	friend class Dispatcher;

	explicit EventScope(std::shared_ptr<detail::ScopeNode> node)
		: m_node(std::move(node))
	{
	}

	std::shared_ptr<detail::ScopeNode> m_node;
};

class Dispatcher
{
public:
	Dispatcher() = default;
	~Dispatcher() = default;

	[[nodiscard]] EventScope GenScope()
	{
		return EventScope(std::make_shared<detail::ScopeNode>(m_state));
	}

	template<class Ev>
	void ListenOn(SubListener<Ev> listener, int priority = 0)
	{
		static_assert(std::is_base_of_v<Event, Ev>, "Ev must derive from Event.");

		std::scoped_lock lock(m_state->listenersMutex);
		detail::RegisterListenerLocked<Ev>(
			*m_state,
			{},
			false,
			std::move(listener),
			priority
		);
	}

	template<class Ev>
	void Post(std::unique_ptr<Ev> ev)
	{
		static_assert(std::is_base_of_v<Event, Ev>, "Ev must derive from Event.");

		if (!ev)
		{
			return;
		}

		std::scoped_lock lock(m_state->queueMutex);
		m_state->eventsQueue.push_back(std::move(ev));
	}

	void Flush()
	{
		std::vector<std::unique_ptr<Event>> eventsDequeue;
		{
			std::scoped_lock lock(m_state->queueMutex);
			eventsDequeue.swap(m_state->eventsQueue);
		}

		for (const auto& event : eventsDequeue)
		{
			if (!event)
			{
				continue;
			}

			std::vector<detail::SubListenerData> handlersCopy;
			{
				std::scoped_lock lock(m_state->listenersMutex);
				auto it = m_state->listeners.find(std::type_index(typeid(*event)));
				if (it == m_state->listeners.end())
				{
					continue;
				}
				handlersCopy = it->second;
			}

			for (const auto& handler : handlersCopy)
			{
				if (event->Handled)
				{
					break;
				}

				if (auto node = handler.scopeNode.lock(); handler.isScoped && (!node || node->active.load(std::memory_order::seq_cst))
				{
					continue;
				}

				handler.listener(*event);
			}
		}
	}

private:
	std::shared_ptr<detail::DispatcherState> m_state = std::make_shared<detail::DispatcherState>();
};

} // namespace tb::events

#endif 