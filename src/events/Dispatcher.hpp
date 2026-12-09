#ifndef TB_EVENTS_DISPATCHER_HPP
#define TB_EVENTS_DISPATCHER_HPP

#include "events/Event.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tb::events
{

#define TB_BIND_LISTENER(fn) [this](auto&&... args) -> decltype(auto) { return this->fn(std::forward<decltype(args)>(args)...); }

template<class Ev>
using ListenerRef = std::function<void(const Ev&)>;

class Dispatcher;
class ScopedDispatcher;

class Dispatcher : public std::enable_shared_from_this<Dispatcher>
{
public:
	using ScopeId = std::uint64_t;

	Dispatcher() = default;
	~Dispatcher() = default;

	Dispatcher(const Dispatcher&) = delete;
	Dispatcher& operator=(const Dispatcher&) = delete;
	Dispatcher(Dispatcher&&) = delete;
	Dispatcher& operator=(Dispatcher&&) = delete;

	[[nodiscard]] std::unique_ptr<ScopedDispatcher> GetScopedDispatcher();

	template<class Ev>
	void RegisterListener(ListenerRef<Ev> listener, int priority = 0);

	template<class Ev, class... Args>
	void Push(Args&&... args);

	void Push(std::unique_ptr<Event> event, std::type_index type);

	void Dispatch();

private:
	friend class ScopedDispatcher;

	struct ListenerData
	{
		std::optional<ScopeId> scope_id{ std::nullopt };
		int priority{ 0 };
		ListenerRef<tb::events::Event> listener;
	}; // st ListenerData

	struct QueuedEvent
	{
		std::type_index type;
		std::unique_ptr<Event> event;
	}; // st QueuedEvent

	template<class Ev>
	void RegisterScopedListener(ScopeId scope_id, ListenerRef<Ev> listener, int priority = 0);

	void InsertListener(std::type_index type, ListenerData data);
	void UnregisterScope(ScopeId scope_id);

	mutable std::mutex m_mutex;
	ScopeId m_next_scope_id{ 1 };
	std::unordered_map<std::type_index, std::vector<ListenerData>> m_listeners;
	std::queue<QueuedEvent> m_event_queue;
}; // cl Dispatcher

class ScopedDispatcher
{
private:
	struct Passkey
	{
		explicit Passkey() = default;
	};

public:
	ScopedDispatcher(Passkey, std::weak_ptr<Dispatcher> dispatcher, Dispatcher::ScopeId scope_id);
	~ScopedDispatcher();

	ScopedDispatcher(const ScopedDispatcher&) = delete;
	ScopedDispatcher& operator=(const ScopedDispatcher&) = delete;
	ScopedDispatcher(ScopedDispatcher&&) = delete;
	ScopedDispatcher& operator=(ScopedDispatcher&&) = delete;

	template<class Ev>
	void ListenOn(ListenerRef<Ev> ref, int priority = 0);

	template<class Ev, class... Args>
	void Push(Args&&... args);

	void Push(std::unique_ptr<Event> event, std::type_index type);

private:
	friend class Dispatcher;

	std::weak_ptr<Dispatcher> m_dispatcher;
	Dispatcher::ScopeId m_scope_id;
}; // cl ScopedDispatcher

// --- Template Implementations ---

template<class Ev>
void Dispatcher::RegisterListener(ListenerRef<Ev> listener, int priority)
{
	static_assert(std::is_base_of_v<Event, Ev>, "Ev must derive from tb::events::Event");
	if (!listener)
	{
		return;
	}

	ListenerData data{
		.scope_id = std::nullopt,
		.priority = priority,
		.listener = [fn = std::move(listener)](const Event& ev) {
			fn(static_cast<const Ev&>(ev));
		}
	};

	InsertListener(std::type_index(typeid(Ev)), std::move(data));
}

template<class Ev>
void Dispatcher::RegisterScopedListener(ScopeId scope_id, ListenerRef<Ev> listener, int priority)
{
	static_assert(std::is_base_of_v<Event, Ev>, "Ev must derive from tb::events::Event");
	if (!listener)
	{
		return;
	}

	ListenerData data{
		.scope_id = scope_id,
		.priority = priority,
		.listener = [fn = std::move(listener)](const Event& ev) {
			fn(static_cast<const Ev&>(ev));
		}
	};

	InsertListener(std::type_index(typeid(Ev)), std::move(data));
}

template<class Ev, class... Args>
void Dispatcher::Push(Args&&... args)
{
	static_assert(std::is_base_of_v<Event, Ev>, "Ev must derive from tb::events::Event");
	Push(std::make_unique<Ev>(std::forward<Args>(args)...), std::type_index(typeid(Ev)));
}

template<class Ev>
void ScopedDispatcher::ListenOn(ListenerRef<Ev> ref, int priority)
{
	if (auto dispatcher = m_dispatcher.lock())
	{
		dispatcher->RegisterScopedListener<Ev>(m_scope_id, std::move(ref), priority);
	}
}

template<class Ev, class... Args>
void ScopedDispatcher::Push(Args&&... args)
{
	static_assert(std::is_base_of_v<Event, Ev>, "Ev must derive from tb::events::Event");
	if (auto dispatcher = m_dispatcher.lock())
	{
		dispatcher->Push<Ev>(std::forward<Args>(args)...);
	}
}

} // ns tb::events

#endif