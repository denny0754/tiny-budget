#ifndef TB_MODELS_MIGRATIONS_SECURITY_HPP
#define TB_MODELS_MIGRATIONS_SECURITY_HPP

#include <memory>

namespace Wt::Dbo
{
class Session;
} // ns Wt::Dbo

namespace tb::dbo::mgr::security
{

bool MigrationV1_0(const std::shared_ptr<Wt::Dbo::Session>& session);

} // ns tb::dbo::mgr

#endif