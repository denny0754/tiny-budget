#ifndef TB_UI_STORES_BOOK_STORE_HPP
#define TB_UI_STORES_BOOK_STORE_HPP

#include "ui/stores/GenericStore.hpp"
#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/Book.hpp"

#include <cstdint>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tb::ui
{

class BookStore : public tb::ui::GenericStore
{
public:
	using BookResult = tb::dto::DataResult<tb::dto::Book>;
	using BookListResult = tb::dto::SlicedDataResult<tb::dto::Book>;
	using BookCountResult = tb::dto::DataCountResult;
	using DeleteBookResult = tb::dto::EmptyDataResult;

	template<typename Result>
	using BookCallback = std::function<void(const Result&)>;

	explicit BookStore(tb::db::DatabaseWorker& db_worker);

	void CreateBook(tb::dto::CreateBookCommand data, BookCallback<BookResult> callback = nullptr);

	void UpdateBook(tb::dto::UpdateBookCommand data, BookCallback<BookResult> callback = nullptr);

	void DeleteBook(std::string guid, BookCallback<DeleteBookResult> callback = nullptr);

	void FetchBook(std::string guid, BookCallback<BookResult> callback = nullptr);

	void FetchBooks(tb::dto::QueryBookCommand query = {}, BookCallback<BookListResult> callback = nullptr);

	void FetchCount(BookCallback<BookCountResult> callback = nullptr);

	void SelectBook(const tb::dto::Book& book);

	void ClearSelectedBook() noexcept;

	[[nodiscard]] const std::vector<tb::dto::Book>& GetBooks() const noexcept;

	[[nodiscard]] const std::optional<tb::dto::Book>& GetSelectedBook() const noexcept;

	[[nodiscard]] std::uint64_t GetTotalCount() const noexcept;

	[[nodiscard]] bool IsLoading() const noexcept;

protected:
	void ResetStore() override;

private:
	tb::db::DatabaseWorker& m_dbWorker;

	std::vector<tb::dto::Book> m_books;
	std::unordered_map<std::string, std::size_t> m_bookIndexByGuid;
	std::optional<tb::dto::Book> m_selectedBook{ std::nullopt };
	std::uint64_t m_totalCount{ 0 };
	std::uint64_t m_generation{ 0 };
	std::uint64_t m_listRequestGeneration{ 0 };
	std::uint64_t m_countRequestGeneration{ 0 };
	std::uint64_t m_selectionRequestGeneration{ 0 };
	std::uint32_t m_inFlight{ 0 };

	void RebuildBookIndex();
}; // cl BookStore

} // ns tb::ui

#endif