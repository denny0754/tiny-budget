#ifndef TB_CORE_DB_REPO_CURRENCY_REPOSITORY_HPP
#define TB_CORE_DB_REPO_CURRENCY_REPOSITORY_HPP

#include "core/db/repo/Repository.hpp"
#include "core/models/dto/Currency.hpp"

#include <string>

namespace tb::db
{

class CurrencyRepository : public tb::db::Repository
{
public:
	explicit CurrencyRepository(const std::shared_ptr<Wt::Dbo::Session>& session);

	tb::dto::DataResult<tb::dto::Currency> GetOne(
		const std::string& guid,
		const std::string& language_iso_code = {}
	) const;

	tb::dto::SlicedDataResult<tb::dto::Currency> GetMany(const tb::dto::QueryCurrencyCommand& query = {}) const;

	tb::dto::DataCountResult Count(const tb::dto::QueryCurrencyCommand& query = {}) const;
}; // cl CurrencyRepository

} // ns tb::db

#endif