#include "events/Dispatcher.hpp"

#include <algorithm>

namespace tb::events
{

// --- Dispatcher ---

std::unique_ptr<ScopedDispatcher> Dispatcher::GetScopedDispatcher()
{
	ScopeId id{};
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		id = m_next_scope_id++;
	}

	return std::make_unique<ScopedDispatcher>(
		ScopedDispatcher::Passkey{},
		weak_from_this(),
		id
	);
}

void Dispatcher::Push(std::unique_ptr<Event> event, std::type_index type)
{
	if (!event)
	{
		return;
	}

	std::scoped_lock<std::mutex> lock(m_mutex);
	m_event_queue.push(QueuedEvent{ type, std::move(event) });
}

void Dispatcher::Dispatch()
{
	std::queue<QueuedEvent> local_queue;
	{
		std::scoped_lock<std::mutex> lock(m_mutex);
		if (m_event_queue.empty())
		{
			return;
		}
		std::swap(local_queue, m_event_queue);
	}

	while (!local_queue.empty())
	{
		QueuedEvent item = std::move(local_queue.front());
		local_queue.pop();

		std::vector<ListenerData> snapshot;
		{
			std::scoped_lock<std::mutex> lock(m_mutex);
			auto it = m_listeners.find(item.type);
			if (it == m_listeners.end() || it->second.empty())
			{
				continue;
			}
			snapshot = it->second;
		}

		for (const auto& entry : snapshot)
		{
			if (item.event->Handled)
			{
				break;
			}

			// Verify scoped listener was not unregistered by a preceding listener during this dispatch
			if (entry.scope_id.has_value())
			{
				std::scoped_lock<std::mutex> lock(m_mutex);
				auto it = m_listeners.find(item.type);
				if (it == m_listeners.end())
				{
					break;
				}
				const bool still_registered = std::ranges::any_of(it->second, [id = *entry.scope_id](const ListenerData& d) { return d.scope_id == id; });
				if (!still_registered)
				{
					continue;
				}
			}

			entry.listener(*item.event);
		}
	}
}

void Dispatcher::InsertListener(std::type_index type, ListenerData data)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto& vec = m_listeners[type];

	// Keep sorted in descending order of priority (higher priority executes first)
	auto pos = std::upper_bound(
		vec.begin(),
		vec.end(),
		data.priority,
		[](int prio, const ListenerData& existing) { return prio > existing.priority; }
	);
	vec.insert(pos, std::move(data));
}

void Dispatcher::UnregisterScope(ScopeId scope_id)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	for (auto& [type, vec] : m_listeners)
	{
		std::erase_if(vec, [scope_id](const ListenerData& data) {
			return data.scope_id == scope_id;
			});
	}
}

// --- ScopedDispatcher ---

ScopedDispatcher::ScopedDispatcher(Passkey, std::weak_ptr<Dispatcher> dispatcher, Dispatcher::ScopeId scope_id)
	: m_dispatcher(std::move(dispatcher))
	, m_scope_id(scope_id)
{
}

ScopedDispatcher::~ScopedDispatcher()
{
	if (auto dispatcher = m_dispatcher.lock())
	{
		dispatcher->UnregisterScope(m_scope_id);
	}
}

void ScopedDispatcher::Push(std::unique_ptr<Event> event, std::type_index type)
{
	if (auto dispatcher = m_dispatcher.lock())
	{
		dispatcher->Push(std::move(event), type);
	}
}

} // ns tb::events