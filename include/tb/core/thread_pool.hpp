#ifndef TB_CORE_THREAD_POOL_HPP
#define TB_CORE_THREAD_POOL_HPP

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>

namespace tb::core
{

class ThreadPool
{
public:
	using PoolTask = std::function<void()>;

	ThreadPool(std::size_t max_thread = std::thread::hardware_concurrency());

	~ThreadPool();

	void PostTask(tb::core::ThreadPool::PoolTask task);

private:

	std::vector<std::thread> m_threadPool;

	std::mutex m_poolMutex;

	std::condition_variable m_poolWaiter;

	std::queue<tb::core::ThreadPool::PoolTask> m_tasksQueue;

	std::stop_source m_stopSource;

}; // cl ThreadPool

} // ns tb

#endif