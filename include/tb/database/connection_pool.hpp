#ifndef TB_DB_CONNECTION_POOL_HPP
#define TB_DB_CONNECTION_POOL_HPP

#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include <duckdb.h>

namespace tb::db
{

class ConnectionPool
{
public:
	ConnectionPool() = default;

	ConnectionPool(
		std::shared_ptr<duckdb_database> database,
		std::size_t max_connections
	);

	~ConnectionPool();

	std::shared_ptr<duckdb_connection> RequestConnection();

private:
	std::size_t m_maxConnections{ 8 };

	std::shared_ptr<duckdb_database> m_database;

	std::vector<std::shared_ptr<duckdb_connection>> m_connections;

	std::mutex m_connectionMutex;
	std::condition_variable m_connectionWaiter;
}; // cl ConnectionPool

} // ns tb::db

#endif