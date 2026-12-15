#ifndef TB_CORE_DB_REPO_PRODUCT_REPOSITORY_HPP
#define TB_CORE_DB_REPO_PRODUCT_REPOSITORY_HPP

#include "core/db/repo/Repository.hpp"
#include "core/models/dto/Product.hpp"

namespace tb::db
{

class ProductRepository : public tb::db::Repository
{
public:
	explicit ProductRepository(const std::shared_ptr<Wt::Dbo::Session>& session);

	tb::dto::DataResult<tb::dto::Product> Create(const tb::dto::CreateProductCommand& data);

	tb::dto::DataResult<tb::dto::Product> Update(const tb::dto::UpdateProductCommand& data);

	tb::dto::EmptyDataResult Delete(const std::string& guid);

	tb::dto::DataResult<tb::dto::Product> GetOne(const std::string& guid) const;

	tb::dto::SlicedDataResult<tb::dto::Product> GetMany(const tb::dto::QueryProductCommand& query = {}) const;

	tb::dto::DataCountResult Count(const tb::dto::QueryProductCommand& query = {}) const;
}; // cl ProductRepository

} // ns tb::db

#endif