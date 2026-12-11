#include "GenericSession.hpp"
#include "utils/Logger.hpp"

#include <Wt/Dbo/backend/Sqlite3.h>

namespace tb::db
{

void GenericSession::Open(
	const std::filesystem::path& dbPath,
	const std::string& hexKey256
)
{
	TB_LOG_CORE_INF("Opening database '{}'.", dbPath);
	bool isMemoryDb = dbPath == ":memory:";
	bool error = false;

	// Ensuring that all paths exists(only if not a memory db)
	if (!isMemoryDb)
	{
		std::filesystem::create_directories(dbPath.parent_path());
	}

	try
	{
		std::unique_ptr<Wt::Dbo::backend::Sqlite3> sqliteBackend = std::make_unique<Wt::Dbo::backend::Sqlite3>(dbPath.string());
		// Database encryption only for percistent databases(file) and with a defined key.
		if (!isMemoryDb && hexKey256.length() > 0)
		{
			sqliteBackend->executeSql(std::format("PRAGMA KEY {}", hexKey256));
			sqliteBackend->executeSql("SELECT count(*) FROM sqlite_master;");
		}
		sqliteBackend->executeSql("PRAGMA journal_mode = WAL;");
		sqliteBackend->executeSql("PRAGMA foreign_keys = ON;");

		m_session = std::make_shared<Wt::Dbo::Session>();
		m_session->setConnection(std::move(sqliteBackend));
	}
	catch (Wt::Dbo::Exception& e)
	{
		TB_LOG_CORE_CRT("Error while opening security database. Details below: \n\t{}", e.what());
		error = true;
	}

	if (!error)
	{
		MapClasses();
		Migrate();
	}
}

const std::shared_ptr<Wt::Dbo::Session>& GenericSession::Session() const noexcept
{
	return m_session;
}

void GenericSession::Migrate()
{
	Wt::Dbo::Transaction tx(*m_session);

	const int currentVersion = m_session->query<int>("SELECT user_version FROM pragma_user_version").resultValue();
	const int targetVersion = ApplyMigrations(currentVersion);
	TB_LOG_CORE_DBG("Migrating database from version '{}' to '{}'.", currentVersion, targetVersion);

	if (targetVersion < currentVersion)
	{
		TB_LOG_CORE_CRT("Database schema version ({}) is newer than application schema version ({}).", currentVersion, targetVersion);
		//throw Wt::Dbo::Exception(
		//	std::format(
		//		"Database schema version ({}) is newer than application schema version ({}).",
		//		currentVersion,
		//		targetVersion
		//	)
		//);
	}

	if (targetVersion > currentVersion)
	{
		m_session->execute(std::format("PRAGMA user_version = {};", targetVersion));
	}

	tx.commit();
}

} // ns tb::db