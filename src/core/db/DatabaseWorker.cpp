#include "DatabaseWorker.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <exception>

namespace tb::db
{

void DatabaseWorker::Start()
{
	m_executor = std::jthread(std::bind_front(&DatabaseWorker::Run, this));
	m_authExecutor = std::jthread(std::bind_front(&DatabaseWorker::RunAuthentication, this));
}

void DatabaseWorker::Stop()
{
	if (m_authExecutor.joinable())
	{
		m_authExecutor.request_stop();
		m_authConditionalWait.notify_all();
		m_authExecutor.join();
	}

	if (m_executor.joinable())
	{
		m_executor.request_stop();
		m_conditionalWait.notify_all();
		m_executor.join();
	}

	m_userSession.reset();
	m_securitySession.reset();
}

void DatabaseWorker::InitializeSecuritySession(const std::string& dbPath, const std::string& hexKey256)
{
	TB_LOG_CORE_DBG("Initializing Security Session.");
	m_securitySession = std::make_unique<tb::db::SecuritySession>();
	m_securitySession->Open(dbPath, hexKey256);
}

void DatabaseWorker::InitializeUserSession(
	const std::string& dbPath,
	const std::string& hexKey256,
	std::function<void(bool)> ready)
{
	std::scoped_lock<std::mutex> lock(m_mutex);
	const std::uint64_t epoch = m_userEpoch.fetch_add(1, std::memory_order_relaxed) + 1;
	std::erase_if(m_tasks, [](const InternalTaskData& queued) {
		return queued.type == InternalTaskType::UserTask ||
			queued.type == InternalTaskType::ControlTask;
	});
	InternalTaskData data{};
	data.type = InternalTaskType::ControlTask;
	data.priority = TaskPriority::SessionTransition;
	data.epoch = epoch;
	data.handler = [this, dbPath, hexKey256, epoch, ready]()
		{
			TB_LOG_CORE_DBG("Initializing User Database Session: {}", dbPath);
			bool initialized = false;
			try
			{
				m_userSession = std::make_unique<tb::db::UserSession>();
				m_userSession->Open(dbPath, hexKey256);
				initialized = m_userSession->Session() != nullptr &&
					epoch == m_userEpoch.load(std::memory_order_relaxed);
			}
			catch (const std::exception& error)
			{
				m_userSession.reset();
				TB_LOG_CORE_ERR("Failed to initialize the user database session: {}", error.what());
			}
			if (ready)
			{
				ready(initialized);
			}
		};
	if (m_tasks.size() >= m_maxQueueSize)
	{
		TB_LOG_CORE_ERR("DatabaseWorker: cannot queue user-session initialization; task queue is full.");
		if (ready)
		{
			ready(false);
		}
		return;
	}
	m_tasks.emplace_back(std::move(data));
	m_conditionalWait.notify_one();
}

void DatabaseWorker::Run(std::stop_token token)
{
	while (!token.stop_requested())
	{
		{
			std::unique_lock lock(m_mutex);
			m_conditionalWait.wait(lock, token, [this] { return !m_tasks.empty(); });

			if (token.stop_requested())
			{
				break;
			}

			m_execTasks.swap(m_tasks);
		}

		std::stable_sort(m_execTasks.begin(), m_execTasks.end(), [](const auto& left, const auto& right) {
			return left.priority < right.priority;
		});

		for (auto& task : m_execTasks)
		{
			if (token.stop_requested())
			{
				break;
			}
			switch (task.type)
			{
				case InternalTaskType::SystemTask:
				{
					if (m_securitySession)
					{
						TB_LOG_CORE_TRC("DatabaseWorker::Run - Handling SystemTask");
						std::get<InternalTaskData::SystemTaskHandlerRef>(task.handler)(*m_securitySession);
					}
					break;
				}
				case InternalTaskType::UserTask:
				{
					if (m_userSession && task.epoch == m_userEpoch.load(std::memory_order_relaxed))
					{
						TB_LOG_CORE_TRC("DatabaseWorker::Run - Handling UserTask");
						std::get<InternalTaskData::UserTaskHandlerRef>(task.handler)(*m_userSession);
					}
					break;
				}
				case InternalTaskType::ControlTask:
				{
					if (task.epoch == m_userEpoch.load(std::memory_order_relaxed))
					{
						TB_LOG_CORE_TRC("DatabaseWorker::Run - Handling ControlTask");
						std::get<InternalTaskData::ControlTaskHandlerRef>(task.handler)();
					}
					break;
				}
				default:
				{
					//TODO: Log "Unknown database task type"
					TB_LOG_CORE_WRN("Unknown database task type pushed to queue. Ignoring the entry.");
					break;
				}
			}
		}
		m_execTasks.clear();
		m_conditionalWait.notify_all();
	}
}

void DatabaseWorker::RunAuthentication(std::stop_token token)
{
	while (!token.stop_requested())
	{
		std::vector<InternalTaskData> batch;
		{
			std::unique_lock lock(m_mutex);
			m_authConditionalWait.wait(lock, token, [this] { return !m_authTasks.empty(); });
			if (token.stop_requested())
			{
				break;
			}
			batch.swap(m_authTasks);
		}

		std::stable_sort(batch.begin(), batch.end(), [](const auto& left, const auto& right) {
			return left.priority < right.priority;
		});
		for (auto& task : batch)
		{
			if (token.stop_requested())
			{
				break;
			}
			if (m_securitySession && task.type == InternalTaskType::SystemTask)
			{
				TB_LOG_CORE_TRC("DatabaseWorker::RunAuthentication - Handling authentication task");
				std::get<InternalTaskData::SystemTaskHandlerRef>(task.handler)(*m_securitySession);
			}
		}
	}
}

bool DatabaseWorker::PostSystemTask(
	std::function<void(const tb::db::SecuritySession&)> task,
	TaskPriority priority)
{
	TB_LOG_CORE_TRC("DatabaseWorker::PostSystemTask: New task posted.");
	std::scoped_lock<std::mutex> lock(m_mutex);
	if (m_authTasks.size() >= m_maxQueueSize)
	{
		TB_LOG_CORE_ERR("DatabaseWorker: rejecting authentication task because the authentication queue is full.");
		return false;
	}
	InternalTaskData data{};
	data.handler = std::move(task);
	data.type = InternalTaskType::SystemTask;
	data.priority = priority;
	m_authTasks.emplace_back(std::move(data));
	m_authConditionalWait.notify_one();
	return true;
}

bool DatabaseWorker::PostUserTask(
	std::function<void(const tb::db::UserSession&)> task,
	TaskPriority priority)
{
	TB_LOG_CORE_TRC("DatabaseWorker::PostUserTask: New task posted.");
	std::scoped_lock<std::mutex> lock(m_mutex);
	if (m_tasks.size() >= m_maxQueueSize)
	{
		TB_LOG_CORE_ERR("DatabaseWorker: rejecting UserTask because the task queue is full.");
		return false;
	}
	InternalTaskData data{};
	data.handler = std::move(task);
	data.type = InternalTaskType::UserTask;
	data.priority = priority;
	data.epoch = m_userEpoch.load(std::memory_order_relaxed);
	m_tasks.emplace_back(std::move(data));
	m_conditionalWait.notify_one();
	return true;
}

void DatabaseWorker::CloseUserSession(std::function<void()> closed)
{
	std::scoped_lock<std::mutex> lock(m_mutex);
	const std::uint64_t epoch = m_userEpoch.fetch_add(1, std::memory_order_relaxed) + 1;

	// Discard any pending queries queued for the session being closed
	std::erase_if(m_tasks, [](const InternalTaskData& task) {
		return task.type == InternalTaskType::UserTask ||
			task.type == InternalTaskType::ControlTask;
		});

	InternalTaskData data{};
	data.type = InternalTaskType::ControlTask;
	data.priority = TaskPriority::SessionTransition;
	data.epoch = epoch;
	data.handler = [this, closed = std::move(closed)]()
		{
			TB_LOG_CORE_DBG("Closing User Database Session.");
			m_userSession.reset();
			if (closed)
			{
				closed();
			}
		};
	m_tasks.emplace_back(std::move(data));
	m_conditionalWait.notify_one();
}

} // ns tb::db