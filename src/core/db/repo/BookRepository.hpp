#ifndef TB_CORE_DB_REPO_BOOK_REPOSITORY_HPP
#define TB_CORE_DB_REPO_BOOK_REPOSITORY_HPP

#include "core/db/repo/Repository.hpp"
#include "core/models/dto/Book.hpp"

namespace tb::db
{

class BookRepository : public tb::db::Repository
{
public:
	explicit BookRepository(const std::shared_ptr<Wt::Dbo::Session>& session);

	tb::dto::DataResult<tb::dto::Book> Create(const tb::dto::CreateBookCommand& data);

	tb::dto::DataResult<tb::dto::Book> Update(const tb::dto::UpdateBookCommand& data);

	tb::dto::EmptyDataResult Delete(const std::string& guid);

	tb::dto::DataResult<tb::dto::Book> GetOne(const std::string& guid) const;

	tb::dto::SlicedDataResult<tb::dto::Book> GetMany(const tb::dto::QueryBookCommand& query = {}) const;

	tb::dto::DataCountResult Count() const;
}; // cl BookRepository

}

#endif