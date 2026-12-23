#include <tb/core/event_bus.hpp>

#include <tb/core/bus_authorization_sequence.hpp>

namespace tb::core
{

EventBus::EventBus()
	: m_threadPool{}
{
	m_executor = std::jthread(std::bind_front(&EventBus::Run, this));
}

EventBus::~EventBus()
{
	if (m_executor.joinable())
	{
		m_executor.request_stop();
		m_executor.join();
	}
}

std::shared_ptr<tb::core::ObserverRegistry> EventBus::CreateObserverRegistry(tb::core::ModuleId module_id)
{
	{
		std::scoped_lock<std::mutex> lock(m_queueMutex);
		auto observer = std::make_shared<tb::core::ObserverRegistry>(module_id);
		m_observersRegistry.push_back(std::move(observer));
		return m_observersRegistry.back();
	}
}

bool EventBus::PutMessage(
	const std::string& queue,
	tb::core::Message message
)
{
	{
		std::scoped_lock<std::mutex> lock(m_queueMutex);
		auto modId = message.GetSourceModuleId();
		if (tb::core::CheckModuleAuthorization(message.GetSourceModuleId(), queue))
		{
			m_waitingQueue.emplace_back(queue, message);
			return true;
		}
	}
	return false;
}

void EventBus::Run(std::stop_token stop_token)
{
	while (!stop_token.stop_requested())
	{
		{
			std::unique_lock<std::mutex> lock(m_queueMutex);

			m_queueWaiter.wait(lock);

			// Erase observers that went out-of-scope on the co-owner class.
			std::erase_if(m_observersRegistry, [](const std::shared_ptr<tb::core::ObserverRegistry>& registry) -> bool
				{
					return registry.use_count() == 1;
				}
			);

			m_waitingQueue.swap(m_executionQueue);
		}

		for (const std::pair<std::string, tb::core::Message>& queueMsg : m_executionQueue)
		{
			const std::shared_ptr<tb::core::ObserverRegistry>& registry = *(std::ranges::find_if(m_observersRegistry, [queue = queueMsg.first](const std::shared_ptr<tb::core::ObserverRegistry>& registry) -> bool
				{
					return registry->IsQueueUsed(queue);
				}
			));

			const std::vector<tb::core::Observer>& observers = registry->GetQueueObservers(queueMsg.first);
			for (tb::core::Observer observer : observers)
			{
				m_threadPool.PostTask([obs = std::move(observer), msg = queueMsg.second]()
					{
						obs(msg);
					}
				);
			}
		}
	}
}

} // tb::acr