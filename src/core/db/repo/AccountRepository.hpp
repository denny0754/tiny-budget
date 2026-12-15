#ifndef TB_CORE_DB_REPO_ACCOUNT_REPOSITORY_HPP
#define TB_CORE_DB_REPO_ACCOUNT_REPOSITORY_HPP

#include "core/db/repo/Repository.hpp"
#include "core/models/dto/Account.hpp"

#include <memory>
#include <string>

namespace tb::db
{

class AccountRepository : public tb::db::Repository
{
public:
	explicit AccountRepository(const std::shared_ptr<Wt::Dbo::Session>& session);

	tb::dto::DataResult<tb::dto::Account> Create(
		const tb::dto::CreateAccountCommand& data,
		const std::string& language_iso_code = {}
	);

	tb::dto::DataResult<tb::dto::Account> Update(
		const tb::dto::UpdateAccountCommand& data,
		const std::string& language_iso_code = {}
	);

	tb::dto::EmptyDataResult Delete(const std::string& guid);

	tb::dto::DataResult<tb::dto::Account> GetOne(
		const std::string& guid,
		const std::string& language_iso_code = {}
	) const;

	tb::dto::SlicedDataResult<tb::dto::Account> GetMany(const tb::dto::QueryAccountCommand& query = {}) const;

	tb::dto::DataCountResult Count(const tb::dto::QueryAccountCommand& query = {}) const;
}; // cl AccountRepository

} // ns tb::db

#endif