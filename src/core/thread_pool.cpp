#include <tb/core/thread_pool.hpp>

namespace tb::core
{

ThreadPool::ThreadPool(std::size_t max_thread)
{
	for (std::size_t thIndex = 0; thIndex < max_thread; thIndex++)
	{
		m_threadPool.emplace_back([this]()
			{
				while (!m_stopSource.stop_requested())
				{
					ThreadPool::PoolTask task;
					{
						std::unique_lock<std::mutex> lock(this->m_poolMutex);
						// Wait for a new task or a stop is requested.
						m_poolWaiter.wait(lock, [this]()
							{
								return !m_tasksQueue.empty() || m_stopSource.stop_requested();
							}
						);

						// If the queue is empty and a stop has been requested, continue.
						// `while` condition will break the loop on its own.
						if (m_tasksQueue.empty() && m_stopSource.stop_requested())
						{
							continue;
						}

						task = std::move(m_tasksQueue.front());
						m_tasksQueue.pop();
					}
					if (task)
					{
						task();
					}
				}
			}
		);
	}
}

void ThreadPool::PostTask(tb::core::ThreadPool::PoolTask task)
{
	{
		std::unique_lock<std::mutex> lock(m_poolMutex);
		m_tasksQueue.push(std::move(task));
	}
	m_poolWaiter.notify_one();
}

ThreadPool::~ThreadPool()
{
	{
		std::unique_lock<std::mutex> lock(m_poolMutex);
		m_stopSource.request_stop();
	}
	for (auto& thread : m_threadPool)
	{
		thread.join();
	}
}

}