#ifndef TB_CORE_DB_DATABASE_WORKER_HPP
#define TB_CORE_DB_DATABASE_WORKER_HPP

#include "SecuritySession.hpp"
#include "UserSession.hpp"

#include <functional>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <variant>
#include <condition_variable>
#include <vector>

namespace tb::db
{

enum class TaskPriority : std::uint8_t
{
	SessionTransition,
	Authentication,
	Mutation,
	Read
};

class DatabaseWorker
{
public:
	DatabaseWorker() = default;

	void Start();

	void Stop();

	void InitializeSecuritySession(const std::string& dbPath, const std::string& hexKey256);

	void InitializeUserSession(
		const std::string& dbPath,
		const std::string& hexKey256,
		std::function<void(bool)> ready = nullptr);

	void CloseUserSession(std::function<void()> closed = nullptr);

	bool PostSystemTask(
		std::function<void(const tb::db::SecuritySession&)> task,
		TaskPriority priority = TaskPriority::Authentication);

	bool PostUserTask(
		std::function<void(const tb::db::UserSession&)> task,
		TaskPriority priority = TaskPriority::Read);

private:
	void Run(std::stop_token token);
	void RunAuthentication(std::stop_token token);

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
		TaskPriority priority{ TaskPriority::Read };
		std::uint64_t epoch{ 0 };
	}; // st InternalTaskData

	std::vector<InternalTaskData> m_tasks;
	std::vector<InternalTaskData> m_execTasks;
	std::vector<InternalTaskData> m_authTasks;

	std::mutex m_mutex;

	std::condition_variable_any m_conditionalWait;
	std::condition_variable_any m_authConditionalWait;

	std::jthread m_executor;
	std::jthread m_authExecutor;
	const std::size_t m_maxQueueSize{ 1024 };
	std::atomic<std::uint64_t> m_userEpoch{ 0 };

}; // cl DatabaseWorker

} // ns tb::db

#endif