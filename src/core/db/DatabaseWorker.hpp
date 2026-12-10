#ifndef TB_CORE_DB_DATABASE_WORKER_HPP
#define TB_CORE_DB_DATABASE_WORKER_HPP

#include "SecuritySession.hpp"
#include "UserSession.hpp"

#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <variant>
#include <condition_variable>

namespace tb::db
{

class DatabaseWorker
{
public:
	DatabaseWorker() = default;

	void Start();

	void Stop();

	void InitializeSecuritySession(const std::string& dbPath, const std::string& hexKey256);

	void InitializeUserSession(const std::string& dbPath, const std::string& hexKey256);

	void CloseUserSession();

	void PostSystemTask(std::function<void(const tb::db::SecuritySession&)> task);

	void PostUserTask(std::function<void(const tb::db::UserSession&)> task);

private:
	void Run(std::stop_token token);

	std::unique_ptr<tb::db::SecuritySession> m_securitySession;
	std::unique_ptr<tb::db::UserSession> m_userSession;

	enum class InternalTaskType
	{
		SystemTask,
		UserTask,
		ControlTask
	}; // ec InternalTaskType

	struct InternalTaskData
	{
		using SystemTaskHandlerRef = std::function<void(const tb::db::SecuritySession&)>;
		using UserTaskHandlerRef = std::function<void(const tb::db::UserSession&)>;
		using ControlTaskHandlerRef = std::function<void()>;
		std::variant<SystemTaskHandlerRef, UserTaskHandlerRef, ControlTaskHandlerRef> handler;
		InternalTaskType type;
	}; // st InternalTaskData

	std::vector<InternalTaskData> m_tasks;
	std::vector<InternalTaskData> m_execTasks;

	std::mutex m_mutex;

	std::condition_variable_any m_conditionalWait;

	std::jthread m_executor;

}; // cl DatabaseWorker

} // ns tb::db

#endif