#ifndef TB_CORE_DB_REPO_ACCOUNT_TYPE_REPOSITORY_HPP
#define TB_CORE_DB_REPO_ACCOUNT_TYPE_REPOSITORY_HPP

#include "core/db/repo/Repository.hpp"
#include "core/models/dto/AccountType.hpp"

#include <memory>
#include <string>

namespace tb::db
{

class AccountTypeRepository : public tb::db::Repository
{
public:
	explicit AccountTypeRepository(const std::shared_ptr<Wt::Dbo::Session>& session);

	tb::dto::DataResult<tb::dto::AccountType> GetOne(
		const std::string& guid,
		const std::string& language_iso_code = {}
	) const;

	tb::dto::SlicedDataResult<tb::dto::AccountType> GetMany(
		const tb::dto::QueryAccountTypeCommand& query = {}
	) const;

	tb::dto::DataCountResult Count(const tb::dto::QueryAccountTypeCommand& query = {}) const;
}; // cl AccountTypeRepository

} // ns tb::db

#endif