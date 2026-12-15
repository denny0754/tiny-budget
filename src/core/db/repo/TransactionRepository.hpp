#ifndef TB_CORE_DB_REPO_TRANSACTION_REPOSITORY_HPP
#define TB_CORE_DB_REPO_TRANSACTION_REPOSITORY_HPP

#include "core/db/repo/Repository.hpp"
#include "core/models/dto/Transaction.hpp"

#include <memory>
#include <string>

namespace tb::db
{

class TransactionRepository : public tb::db::Repository
{
public:
	explicit TransactionRepository(const std::shared_ptr<Wt::Dbo::Session>& session);

	tb::dto::DataResult<tb::dto::Transaction> Create(const tb::dto::CreateTransactionCommand& data);
	tb::dto::DataResult<tb::dto::Transaction> Update(const tb::dto::UpdateTransactionCommand& data);
	tb::dto::EmptyDataResult Delete(const std::string& guid);

	tb::dto::DataResult<tb::dto::Transaction> GetOne(const std::string& guid) const;
	tb::dto::SlicedDataResult<tb::dto::Transaction> GetMany(const tb::dto::QueryTransactionCommand& query = {}) const;
	tb::dto::DataCountResult Count(const tb::dto::QueryTransactionCommand& query = {}) const;
}; // cl TransactionRepository

} // ns tb::db

#endif