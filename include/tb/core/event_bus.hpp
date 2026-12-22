#ifndef TB_CORE_EVENT_BUS_HPP
#define TB_CORE_EVENT_BUS_HPP

#include <tb/core/bus_authorization_sequence.hpp>
#include <tb/core/message.hpp>
#include <tb/core/module_id.hpp>
#include <tb/core/observer_registry.hpp>
#include <tb/core/thread_pool.hpp>

#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <vector>

namespace tb::core
{

class EventBus
{
public:

	EventBus();

	~EventBus();

	[[nodiscard]] std::shared_ptr<tb::core::ObserverRegistry> CreateObserverRegistry(tb::core::ModuleId module_id);

	void PutMessage(
		const std::string& queue,
		tb::core::Message message
	);

private:
	void Run(std::stop_token stop_token);

	std::vector<std::shared_ptr<tb::core::ObserverRegistry>> m_observersRegistry;

	std::vector<std::pair<std::string, tb::core::Message>> m_waitingQueue;
	std::vector<std::pair<std::string, tb::core::Message>> m_executionQueue;

	std::condition_variable m_queueWaiter;

	std::mutex m_queueMutex;

	std::jthread m_executor;

	tb::core::ThreadPool m_threadPool;
}; // cl EventBus

} // ns tb

#endif