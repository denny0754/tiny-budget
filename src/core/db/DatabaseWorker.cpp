#include "DatabaseWorker.hpp"
#include "utils/Logger.hpp"

namespace tb::db
{

void DatabaseWorker::Start()
{
	m_executor = std::jthread(std::bind_front(&DatabaseWorker::Run, this));
}

void DatabaseWorker::Stop()
{
	if (m_executor.joinable())
	{
		m_executor.request_stop();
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

void DatabaseWorker::InitializeUserSession(const std::string& dbPath, const std::string& hexKey256)
{
	std::scoped_lock<std::mutex> lock(m_mutex);
	InternalTaskData data{};
	data.type = InternalTaskType::ControlTask;
	data.handler = [this, dbPath, hexKey256]()
		{
			TB_LOG_CORE_DBG("Initializing User Database Session: {}", dbPath);
			m_userSession = std::make_unique<tb::db::UserSession>();
			m_userSession->Open(dbPath, hexKey256);
		};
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

		for (auto& task : m_execTasks)
		{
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
					if(m_userSession)
					{
						TB_LOG_CORE_TRC("DatabaseWorker::Run - Handling UserTask");
						std::get<InternalTaskData::UserTaskHandlerRef>(task.handler)(*m_userSession);
					}
					break;
				}
				case InternalTaskType::ControlTask:
				{
					TB_LOG_CORE_TRC("DatabaseWorker::Run - Handling ControlTask");
					std::get<InternalTaskData::ControlTaskHandlerRef>(task.handler)();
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
	}
}

void DatabaseWorker::PostSystemTask(std::function<void(const tb::db::SecuritySession&)> task)
{
	TB_LOG_CORE_TRC("DatabaseWorker::PostSystemTask: New task posted.");
	std::scoped_lock<std::mutex> lock(m_mutex);
	InternalTaskData data{};
	data.handler = std::move(task);
	data.type = InternalTaskType::SystemTask;
	m_tasks.emplace_back(std::move(data));
	m_conditionalWait.notify_one();
}

void DatabaseWorker::PostUserTask(std::function<void(const tb::db::UserSession&)> task)
{
	TB_LOG_CORE_TRC("DatabaseWorker::PostUserTask: New task posted.");
	std::scoped_lock<std::mutex> lock(m_mutex);
	InternalTaskData data{};
	data.handler = std::move(task);
	data.type = InternalTaskType::UserTask;
	m_tasks.emplace_back(std::move(data));
	m_conditionalWait.notify_one();
}

void DatabaseWorker::CloseUserSession()
{
	std::scoped_lock<std::mutex> lock(m_mutex);

	// Discard any pending queries queued for the session being closed
	std::erase_if(m_tasks, [](const InternalTaskData& task) {
		return task.type == InternalTaskType::UserTask;
		});

	InternalTaskData data{};
	data.type = InternalTaskType::ControlTask;
	data.handler = [this]()
		{
			TB_LOG_CORE_DBG("Closing User Database Session.");
			m_userSession.reset();
		};
	m_tasks.emplace_back(std::move(data));
	m_conditionalWait.notify_one();
}

} // ns tb::db