#include <tb/database/connection_pool.hpp>

namespace tb::db
{

ConnectionPool::ConnectionPool(
	std::shared_ptr<duckdb_database> database,
	std::size_t max_connections
)
	: m_database(database)
	, m_maxConnections(max_connections)
{
	m_connections.reserve(m_maxConnections);
}

ConnectionPool::~ConnectionPool()
{
	for (const std::shared_ptr<duckdb_connection>& con : m_connections)
	{
		duckdb_disconnect(con.get());
	}
	m_connections.clear();
}

std::shared_ptr<duckdb_connection> ConnectionPool::RequestConnection()
{
	{
		std::unique_lock<std::mutex> lock(m_connectionMutex);

		// We wait for one of these conditions:
		//	1. `m_connections` is empty - first request of the run.
		//	2. `m_connections` already have a free connection (use_count = 1).
		//	3. `m_connections` does not have free connections, but a new one can be created.
		m_connectionWaiter.wait(lock, [this]() -> bool
			{
				return m_connections.empty() || std::ranges::find_if(m_connections, [](const std::shared_ptr<duckdb_connection>& connection)
					{
						return connection.use_count() == 1;
					}
				) != m_connections.end() || m_connections.size() < m_maxConnections;
			}
		);

		auto conIt = std::ranges::find_if(m_connections, [](const std::shared_ptr<duckdb_connection>& connection)
			{
				return connection.use_count() == 1;
			}
		);
		if (conIt != m_connections.end())
		{
			return *conIt;
		}

		if (m_connections.empty() || m_connections.size() < m_maxConnections)
		{
			//IMPORTANT: This needs to be verified. Theoretically, `con` will have `use_count` to 1.
			//			 Then, `m_connections` will increment `use_count` to 2.
			//			 `con` is returned, the method goes out of scope and `use_count` will stay at
			//			 2: one held by `m_connections` and the temporary one by the requestor.
			auto con = std::make_shared<duckdb_connection>();
			duckdb_connect(*m_database.get(), con.get());
			m_connections.emplace_back(con);
			return con;
		}
	}
	return nullptr;
}

} // ns tb::db
