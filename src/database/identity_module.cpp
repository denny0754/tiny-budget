#include <tb/database/identity_module.hpp>

namespace tb::db
{

IdentityModule::IdentityModule(
	tb::core::ModuleContext& module_ctx,
	tb::db::DatabaseContext& database_ctx
)
	: tb::core::Module(tb::core::ModuleId::IdentityModule, module_ctx)
	, m_dbContext(database_ctx)
{

}

void IdentityModule::OnAttach()
{

}

void IdentityModule::OnDetach()
{

}

} // ns tb::db