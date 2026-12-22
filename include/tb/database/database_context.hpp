#ifndef TB_DB_DATABASE_CONTEXT_HPP
#define TB_DB_DATABASE_CONTEXT_HPP

#include <tb/database/connection_pool.hpp>

namespace tb::db
{

struct DatabaseContext
{
	std::shared_ptr<tb::db::ConnectionPool> connectionPool;
}; // st DatabaseContext

}

#endif