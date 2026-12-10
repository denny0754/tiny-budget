#include "core/models/dbo/migrations/Security.hpp"
#include "utils/Logger.hpp"

#include <Wt/Dbo/Dbo.h>

namespace tb::dbo::mgr::security
{

bool MigrationV1_0(const std::shared_ptr<Wt::Dbo::Session>& session)
{	
	bool error = false;

	try
	{
		Wt::Dbo::Transaction trx{ *session };
		session->createTables();
		trx.commit();
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		TB_LOG_CORE_CRT("An error occured while applying Security Migration v1.0");
		TB_LOG_CORE_CRT("Database Error: {}", e.what());
	}
	return error;
}

} // ns tb::dbo::mgr