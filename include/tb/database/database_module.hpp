#ifndef TB_DB_DATABASE_DATABASE_MODULE_HPP
#define TB_DB_DATABASE_DATABASE_MODULE_HPP

#include <tb/core/module.hpp>
#include <tb/core/module_context.hpp>
#include <tb/database/database_context.hpp>

#include <duckdb.h>

#include <memory>

namespace tb::db
{

class DatabaseModule : public tb::core::Module
{
public:
	DatabaseModule(tb::core::ModuleContext& context);

	void OnAttach() override;

	void OnDetach() override;

private:

	tb::db::DatabaseContext m_dbContext{};

	std::shared_ptr<duckdb_database> m_dbConnection;

}; // cl DatabaseModule

} // ns tb::db

#endif