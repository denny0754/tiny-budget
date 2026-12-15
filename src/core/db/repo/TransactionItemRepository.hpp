#ifndef TB_CORE_DB_REPO_TRANSACTION_ITEM_REPOSITORY_HPP
#define TB_CORE_DB_REPO_TRANSACTION_ITEM_REPOSITORY_HPP

#include "core/db/repo/Repository.hpp"
#include "core/models/dto/TransactionItem.hpp"

#include <memory>
#include <string>

namespace tb::db
{

class TransactionItemRepository : public tb::db::Repository
{
public:
	explicit TransactionItemRepository(const std::shared_ptr<Wt::Dbo::Session>& session);

	tb::dto::DataResult<tb::dto::TransactionItem> GetOne(const std::string& guid) const;
	tb::dto::SlicedDataResult<tb::dto::TransactionItem> GetMany(const tb::dto::QueryTransactionItemCommand& query = {}) const;
	tb::dto::DataCountResult Count(const tb::dto::QueryTransactionItemCommand& query = {}) const;
}; // cl TransactionItemRepository

} // ns tb::db

#endif