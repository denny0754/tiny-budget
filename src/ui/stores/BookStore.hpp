#ifndef TB_UI_STORES_BOOK_STORE_HPP
#define TB_UI_STORES_BOOK_STORE_HPP

#include "ui/stores/GenericStore.hpp"
#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/Book.hpp"

#include <cstdint>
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

	// CRUD Operations
	void CreateBook(const tb::dto::CreateBookCommand& book_data, BookCallback<BookResult> callback);
	void UpdateBook(const tb::dto::UpdateBookCommand& book_data, BookCallback<BookResult> callback);
	void DeleteBook(const std::string& guid, BookCallback<DeleteBookResult> callback);
	void GetBook(const std::string& guid, BookCallback<BookResult> callback);

	// Active Book State
	void SetActiveBook(const tb::dto::Book& book);
	void ClearActiveBook() noexcept;
	[[nodiscard]] const std::optional<tb::dto::Book>& GetActiveBook() const noexcept;
	[[nodiscard]] bool HasActiveBook() const noexcept;
	[[nodiscard]] bool IsActiveBook(const std::string& guid) const noexcept;

	// Lazy-loaded Pagination & Cache Control
	void GetPage(
		std::uint32_t page_index,
		std::uint32_t page_size,
		BookCallback<BookListResult> callback,
		const std::string& search_term = {},
		bool force_refresh = false
	);

	void Refresh(BookCallback<DeleteBookResult> callback = nullptr);
	void InvalidateCache();

	[[nodiscard]] std::uint64_t GetTotalCount() const noexcept;
	[[nodiscard]] std::uint32_t GetTotalPages(std::uint32_t page_size) const noexcept;
	[[nodiscard]] bool HasTotalCount() const noexcept;

protected:
	void ResetStore() override;

private:
	void OnBookCreated(const tb::dto::Book& book);
	void OnBookUpdated(const tb::dto::Book& book);
	void OnBookDeleted(const std::string& guid);

	[[nodiscard]] std::optional<std::vector<tb::dto::Book>> TryBuildPageFromCache(
		std::uint32_t offset,
		std::uint32_t page_size
	) const;

	tb::db::DatabaseWorker& m_dbWorker;

	std::optional<tb::dto::Book> m_activeBook;
	std::unordered_map<std::uint32_t, tb::dto::Book> m_cachedBooks;
	std::optional<std::uint64_t> m_totalCount;
	std::string m_activeSearchTerm;
	std::uint64_t m_generation{ 0 };

}; // cl BookStore

} // ns tb::ui

#endif