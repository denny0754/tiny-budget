#include "SecuritySession.hpp"

#include "core/models/dbo/Security.hpp"

namespace tb::db
{
void SecuritySession::MapClasses()
{
	Session()->mapClass<tb::dbo::Identity>("identity");
	Session()->mapClass<tb::dbo::PasswordCredential>("password_credential");
}

int SecuritySession::ApplyMigrations(int currentVersion)
{
	if (currentVersion == 0)
	{
		Session()->createTables();
	}
	if (currentVersion < 2)
	{
		Session()->execute("CREATE UNIQUE INDEX IF NOT EXISTS idx_identity_email ON identity(email)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_password_credential_identity_id ON password_credential(identity_id)");
	}
	return tb::dbo::LATEST_SECURITY_SCHEMA_VERSION;
}

} // ns tb::db