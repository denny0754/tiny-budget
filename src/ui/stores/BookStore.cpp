#include "ui/stores/BookStore.hpp"
#include "core/db/repo/BookRepository.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <utility>

namespace tb::ui
{

BookStore::BookStore(tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{
}

void BookStore::CreateBook(tb::dto::CreateBookCommand data, BookCallback<BookResult> callback)
{
	m_isLoading = true;
	const std::uint64_t generation = m_generation;

	TB_LOG_CORE_TRC("BookStore::CreateBook - Posting create task for book '{}' (generation: {}).", data.name, generation);

	m_dbWorker.PostUserTask(
		[this, generation, data = std::move(data), callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookResult callResult = bookRepo.Create(data);

			this->PostTask(
				[this, generation, result = std::move(callResult), callback = std::move(callback)]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::CreateBook - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					m_isLoading = false;
					if (!result.error)
					{
						m_books.insert(m_books.begin(), result.data);
						++m_totalCount;
						TB_LOG_CORE_INF("BookStore::CreateBook - Book '{}' (GUID: {}) created and cached.", result.data.name, result.data.guid);
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::CreateBook - Failed to create book: {}", result.error_message);
					}

					if (callback)
					{
						callback(result);
					}
				}
			);
		}
	);
}

void BookStore::UpdateBook(tb::dto::UpdateBookCommand data, BookCallback<BookResult> callback)
{
	m_isLoading = true;
	const std::uint64_t generation = m_generation;

	TB_LOG_CORE_TRC("BookStore::UpdateBook - Posting update task for book (GUID: {}, generation: {}).", data.guid, generation);

	m_dbWorker.PostUserTask(
		[this, generation, data = std::move(data), callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookResult callResult = bookRepo.Update(data);

			this->PostTask(
				[this, generation, result = std::move(callResult), callback = std::move(callback)]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::UpdateBook - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					m_isLoading = false;
					if (!result.error)
					{
						auto it = std::ranges::find_if(m_books, [&guid = result.data.guid](const tb::dto::Book& b) {
							return b.guid == guid;
							});
						if (it != m_books.end())
						{
							*it = result.data;
						}

						if (m_selectedBook && m_selectedBook->guid == result.data.guid)
						{
							m_selectedBook = result.data;
						}

						TB_LOG_CORE_INF("BookStore::UpdateBook - Book '{}' (GUID: {}) updated in cache.", result.data.name, result.data.guid);
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::UpdateBook - Failed to update book: {}", result.error_message);
					}

					if (callback)
					{
						callback(result);
					}
				}
			);
		}
	);
}

void BookStore::DeleteBook(std::string guid, BookCallback<DeleteBookResult> callback)
{
	m_isLoading = true;
	const std::uint64_t generation = m_generation;

	TB_LOG_CORE_TRC("BookStore::DeleteBook - Posting delete task for book (GUID: {}, generation: {}).", guid, generation);

	m_dbWorker.PostUserTask(
		[this, generation, guid = std::move(guid), callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			DeleteBookResult callResult = bookRepo.Delete(guid);

			this->PostTask(
				[this, generation, guid = std::move(guid), result = std::move(callResult), callback = std::move(callback)]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::DeleteBook - Discarding stale result for book (GUID: {}, task generation: {}, current: {}).", guid, generation, m_generation);
						return;
					}

					m_isLoading = false;
					if (!result.error)
					{
						const auto removed = std::erase_if(m_books, [&guid](const tb::dto::Book& b) {
							return b.guid == guid;
							});
						if (removed > 0 && m_totalCount > 0)
						{
							--m_totalCount;
						}

						if (m_selectedBook && m_selectedBook->guid == guid)
						{
							m_selectedBook.reset();
						}

						TB_LOG_CORE_INF("BookStore::DeleteBook - Book (GUID: {}) deleted and removed from cache.", guid);
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::DeleteBook - Failed to delete book (GUID: {}): {}", guid, result.error_message);
					}

					if (callback)
					{
						callback(result);
					}
				}
			);
		}
	);
}

void BookStore::FetchBook(std::string guid, BookCallback<BookResult> callback)
{
	m_isLoading = true;
	const std::uint64_t generation = m_generation;

	TB_LOG_CORE_TRC("BookStore::FetchBook - Posting fetch task for book (GUID: {}, generation: {}).", guid, generation);

	m_dbWorker.PostUserTask(
		[this, generation, guid = std::move(guid), callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookResult callResult = bookRepo.GetOne(guid);

			this->PostTask(
				[this, generation, result = std::move(callResult), callback = std::move(callback)]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::FetchBook - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					m_isLoading = false;
					if (!result.error)
					{
						m_selectedBook = result.data;

						auto it = std::ranges::find_if(m_books, [&id = result.data.guid](const tb::dto::Book& b) {
							return b.guid == id;
							});
						if (it != m_books.end())
						{
							*it = result.data;
						}

						TB_LOG_CORE_DBG("BookStore::FetchBook - Fetched and selected book '{}' (GUID: {}).", result.data.name, result.data.guid);
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::FetchBook - Failed to fetch book: {}", result.error_message);
					}

					if (callback)
					{
						callback(result);
					}
				}
			);
		}
	);
}

void BookStore::FetchBooks(tb::dto::QueryBookCommand query, BookCallback<BookListResult> callback)
{
	m_isLoading = true;
	const std::uint64_t generation = m_generation;

	TB_LOG_CORE_TRC("BookStore::FetchBooks - Posting fetch list task (generation: {}).", generation);

	m_dbWorker.PostUserTask(
		[this, generation, query = std::move(query), callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookListResult callResult = bookRepo.GetMany(query);

			this->PostTask(
				[this, generation, result = std::move(callResult), callback = std::move(callback)]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::FetchBooks - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					m_isLoading = false;
					if (!result.error)
					{
						m_books = result.data;
						TB_LOG_CORE_DBG("BookStore::FetchBooks - Cached {} book(s).", m_books.size());
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::FetchBooks - Failed to fetch books: {}", result.error_message);
					}

					if (callback)
					{
						callback(result);
					}
				}
			);
		}
	);
}

void BookStore::FetchCount(BookCallback<BookCountResult> callback)
{
	const std::uint64_t generation = m_generation;

	TB_LOG_CORE_TRC("BookStore::FetchCount - Posting count task (generation: {}).", generation);

	m_dbWorker.PostUserTask(
		[this, generation, callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookCountResult callResult = bookRepo.Count();

			this->PostTask(
				[this, generation, result = std::move(callResult), callback = std::move(callback)]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::FetchCount - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					if (!result.error)
					{
						m_totalCount = result.count;
						TB_LOG_CORE_DBG("BookStore::FetchCount - Updated total book count to {}.", m_totalCount);
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::FetchCount - Failed to fetch book count: {}", result.error_message);
					}

					if (callback)
					{
						callback(result);
					}
				}
			);
		}
	);
}

void BookStore::SelectBook(const tb::dto::Book& book)
{
	m_selectedBook = book;
	TB_LOG_CORE_TRC("BookStore::SelectBook - Selected book '{}' (GUID: {}).", book.name, book.guid);
}

void BookStore::ClearSelectedBook() noexcept
{
	m_selectedBook.reset();
	TB_LOG_CORE_TRC("BookStore::ClearSelectedBook - Cleared selected book.");
}

const std::vector<tb::dto::Book>& BookStore::GetBooks() const noexcept
{
	return m_books;
}

const std::optional<tb::dto::Book>& BookStore::GetSelectedBook() const noexcept
{
	return m_selectedBook;
}

std::uint64_t BookStore::GetTotalCount() const noexcept
{
	return m_totalCount;
}

bool BookStore::IsLoading() const noexcept
{
	return m_isLoading;
}

void BookStore::ResetStore()
{
	++m_generation;
	ClearTasks();
	m_books.clear();
	m_selectedBook.reset();
	m_totalCount = 0;
	m_isLoading = false;
	TB_LOG_CORE_INF("BookStore::ResetStore - Store reset (new generation: {}).", m_generation);
}

} // ns tb::ui