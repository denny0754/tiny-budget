#include <tb/database/database_module.hpp>
#include <tb/database/identity_module.hpp>

#include <thread>

namespace tb::db
{

DatabaseModule::DatabaseModule(tb::core::ModuleContext& context)
	: tb::core::Module(tb::core::ModuleId::DatabaseModule, context)
{

}

void DatabaseModule::OnAttach()
{
	duckdb_config config;

	if (duckdb_create_config(&config) == DuckDBError)
	{
		// Handle error
	}

	std::string maxThreads = std::to_string(std::thread::hardware_concurrency());

	duckdb_set_config(config, "access_mode", "READ_WRITE"); // or READ_ONLY
	duckdb_set_config(config, "threads", maxThreads.c_str());
	duckdb_set_config(config, "max_memory", "8GB");
	duckdb_set_config(config, "default_order", "DESC");

	if (duckdb_open_ext(nullptr, m_dbConnection.get(), config, nullptr) == DuckDBError)
	{
		// Handle error
	}

	duckdb_destroy_config(&config);

	m_dbContext.connectionPool = std::make_shared<tb::db::ConnectionPool>(
		m_dbConnection,
		8
	);

	AddSubModule(std::make_unique<tb::db::IdentityModule>(
		GetModuleContext(),
		m_dbContext
	));
}

void DatabaseModule::OnDetach()
{
	duckdb_close(m_dbConnection.get());
	//duckdb_close(&db);
}

} // ns tb::db