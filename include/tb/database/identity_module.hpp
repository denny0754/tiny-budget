#ifndef TB_DB_IDENTITY_MODULE_HPP
#define TB_DB_IDENTITY_MODULE_HPP

#include <tb/core/module.hpp>
#include <tb/core/module_context.hpp>
#include <tb/core/module_id.hpp>
#include <tb/database/database_context.hpp>

#include <thread>

namespace tb::db
{

class IdentityModule : public tb::core::Module
{
public:
	IdentityModule(tb::core::ModuleContext& module_ctx, tb::db::DatabaseContext& db_ctx);

	void OnAttach() override;

	void OnDetach() override;

protected:

	void OnIdentityRead(const tb::core::Message& message);

	void OnIdentityQuery(const tb::core::Message& message);

	void OnIdentityWrite(const tb::core::Message& message);

	void OnIdentityInsert(const tb::core::Message& message);

	void OnIdentityDelete(const tb::core::Message& message);

private:
	//NOTE: Should we create a dedicated base class (tb::db::ObjectModule)
	//		[which would derive tb::core::Module] so that DB specific 
	tb::db::DatabaseContext m_dbContext;

	std::mutex m_opsWaiter;
}; // cl IdentityModule

} // ns tb::db

#endif