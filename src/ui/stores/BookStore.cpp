#include "ui/stores/BookStore.hpp"
#include "core/db/repo/BookRepository.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <memory>
#include <utility>

namespace tb::ui
{

BookStore::BookStore(tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{
}

void BookStore::CreateBook(tb::dto::CreateBookCommand data, BookCallback<BookResult> callback)
{
	++m_inFlight;
	const std::uint64_t generation = m_generation;
	auto callbackState = std::make_shared<BookCallback<BookResult>>(std::move(callback));

	TB_LOG_CORE_TRC("BookStore::CreateBook - Posting create task for book '{}' (generation: {}).", data.name, generation);

	const bool queued = m_dbWorker.PostUserTask(
		[this, generation, data = std::move(data), callbackState](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookResult callResult = bookRepo.Create(data);

			this->PostTask(
				[this, generation, result = std::move(callResult), callbackState]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::CreateBook - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					if (m_inFlight > 0) --m_inFlight;
					if (!result.error)
					{
						++m_listRequestGeneration;
						++m_countRequestGeneration;
						m_books.insert(m_books.begin(), result.data);
						RebuildBookIndex();
						++m_totalCount;
						TB_LOG_CORE_INF("BookStore::CreateBook - Book '{}' (GUID: {}) created and cached.", result.data.name, result.data.guid);
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::CreateBook - Failed to create book: {}", result.error_message);
					}

					if (*callbackState)
					{
						(*callbackState)(result);
					}
				}
			);
		},
		tb::db::TaskPriority::Mutation);
	if (!queued)
	{
		PostTask([this, generation, callbackState]() {
			if (generation != m_generation) return;
			if (m_inFlight > 0) --m_inFlight;
			BookResult result{};
			result.error = true;
			result.error_message = "The database task queue is full. Please try again.";
			if (*callbackState) (*callbackState)(result);
		});
	}
}

void BookStore::UpdateBook(tb::dto::UpdateBookCommand data, BookCallback<BookResult> callback)
{
	++m_inFlight;
	const std::uint64_t generation = m_generation;
	auto callbackState = std::make_shared<BookCallback<BookResult>>(std::move(callback));

	TB_LOG_CORE_TRC("BookStore::UpdateBook - Posting update task for book (GUID: {}, generation: {}).", data.guid, generation);

	const bool queued = m_dbWorker.PostUserTask(
		[this, generation, data = std::move(data), callbackState](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookResult callResult = bookRepo.Update(data);

			this->PostTask(
				[this, generation, result = std::move(callResult), callbackState]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::UpdateBook - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					if (m_inFlight > 0) --m_inFlight;
					if (!result.error)
					{
						++m_listRequestGeneration;
						const auto index = m_bookIndexByGuid.find(result.data.guid);
						if (index != m_bookIndexByGuid.end())
						{
							m_books[index->second] = result.data;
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

					if (*callbackState)
					{
						(*callbackState)(result);
					}
				}
			);
		},
		tb::db::TaskPriority::Mutation);
	if (!queued)
	{
		PostTask([this, generation, callbackState]() {
			if (generation != m_generation) return;
			if (m_inFlight > 0) --m_inFlight;
			BookResult result{};
			result.error = true;
			result.error_message = "The database task queue is full. Please try again.";
			if (*callbackState) (*callbackState)(result);
		});
	}
}

void BookStore::DeleteBook(std::string guid, BookCallback<DeleteBookResult> callback)
{
	++m_inFlight;
	const std::uint64_t generation = m_generation;
	auto callbackState = std::make_shared<BookCallback<DeleteBookResult>>(std::move(callback));

	TB_LOG_CORE_TRC("BookStore::DeleteBook - Posting delete task for book (GUID: {}, generation: {}).", guid, generation);

	const bool queued = m_dbWorker.PostUserTask(
		[this, generation, guid = std::move(guid), callbackState](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			DeleteBookResult callResult = bookRepo.Delete(guid);

			this->PostTask(
				[this, generation, guid = std::move(guid), result = std::move(callResult), callbackState]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::DeleteBook - Discarding stale result for book (GUID: {}, task generation: {}, current: {}).", guid, generation, m_generation);
						return;
					}

					if (m_inFlight > 0) --m_inFlight;
					if (!result.error)
					{
						++m_listRequestGeneration;
						++m_countRequestGeneration;
						const auto index = m_bookIndexByGuid.find(guid);
						if (index != m_bookIndexByGuid.end())
						{
							m_books.erase(m_books.begin() + static_cast<std::ptrdiff_t>(index->second));
							m_bookIndexByGuid.erase(index);
							RebuildBookIndex();
						}
						if (m_totalCount > 0)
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

					if (*callbackState)
					{
						(*callbackState)(result);
					}
				}
			);
		},
		tb::db::TaskPriority::Mutation);
	if (!queued)
	{
		PostTask([this, generation, callbackState]() {
			if (generation != m_generation) return;
			if (m_inFlight > 0) --m_inFlight;
			DeleteBookResult result{};
			result.error = true;
			result.error_message = "The database task queue is full. Please try again.";
			if (*callbackState) (*callbackState)(result);
		});
	}
}

void BookStore::FetchBook(std::string guid, BookCallback<BookResult> callback)
{
	++m_inFlight;
	const std::uint64_t generation = m_generation;
	const std::uint64_t selectionGeneration = m_selectionRequestGeneration + 1;
	auto callbackState = std::make_shared<BookCallback<BookResult>>(std::move(callback));

	TB_LOG_CORE_TRC("BookStore::FetchBook - Posting fetch task for book (GUID: {}, generation: {}).", guid, generation);

	const bool queued = m_dbWorker.PostUserTask(
		[this, generation, selectionGeneration, guid = std::move(guid), callbackState](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookResult callResult = bookRepo.GetOne(guid);

			this->PostTask(
				[this, generation, selectionGeneration, result = std::move(callResult), callbackState]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::FetchBook - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					if (m_inFlight > 0) --m_inFlight;
					if (!result.error)
					{
						if (selectionGeneration == m_selectionRequestGeneration)
						{
							m_selectedBook = result.data;
						}

						const auto index = m_bookIndexByGuid.find(result.data.guid);
						if (index != m_bookIndexByGuid.end())
						{
							m_books[index->second] = result.data;
						}

						TB_LOG_CORE_DBG("BookStore::FetchBook - Fetched and selected book '{}' (GUID: {}).", result.data.name, result.data.guid);
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::FetchBook - Failed to fetch book: {}", result.error_message);
					}

					if (*callbackState)
					{
						(*callbackState)(result);
					}
				}
			);
		}
	);
	if (!queued)
	{
		PostTask([this, generation, callbackState]() {
			if (generation != m_generation) return;
			if (m_inFlight > 0) --m_inFlight;
			BookResult result{};
			result.error = true;
			result.error_message = "The database task queue is full. Please try again.";
			if (*callbackState) (*callbackState)(result);
		});
	}
	else
	{
		m_selectionRequestGeneration = selectionGeneration;
	}
}

void BookStore::FetchBooks(tb::dto::QueryBookCommand query, BookCallback<BookListResult> callback)
{
	++m_inFlight;
	const std::uint64_t generation = m_generation;
	const std::uint64_t listGeneration = m_listRequestGeneration + 1;
	auto callbackState = std::make_shared<BookCallback<BookListResult>>(std::move(callback));

	TB_LOG_CORE_TRC("BookStore::FetchBooks - Posting fetch list task (generation: {}).", generation);

	const bool queued = m_dbWorker.PostUserTask(
		[this, generation, listGeneration, query = std::move(query), callbackState](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookListResult callResult = bookRepo.GetMany(query);

			this->PostTask(
				[this, generation, listGeneration, result = std::move(callResult), callbackState]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::FetchBooks - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					if (m_inFlight > 0) --m_inFlight;
					if (!result.error)
					{
						if (listGeneration == m_listRequestGeneration)
						{
							m_books = result.data;
							RebuildBookIndex();
							TB_LOG_CORE_DBG("BookStore::FetchBooks - Cached {} book(s).", m_books.size());
						}
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::FetchBooks - Failed to fetch books: {}", result.error_message);
					}

					if (*callbackState)
					{
						(*callbackState)(result);
					}
				}
			);
		}
	);
	if (!queued)
	{
		PostTask([this, generation, callbackState]() {
			if (generation != m_generation) return;
			if (m_inFlight > 0) --m_inFlight;
			BookListResult result{};
			result.error = true;
			result.error_message = "The database task queue is full. Please try again.";
			if (*callbackState) (*callbackState)(result);
		});
	}
	else
	{
		m_listRequestGeneration = listGeneration;
	}
}

void BookStore::FetchCount(BookCallback<BookCountResult> callback)
{
	++m_inFlight;
	const std::uint64_t generation = m_generation;
	const std::uint64_t countGeneration = m_countRequestGeneration + 1;
	auto callbackState = std::make_shared<BookCallback<BookCountResult>>(std::move(callback));

	TB_LOG_CORE_TRC("BookStore::FetchCount - Posting count task (generation: {}).", generation);

	const bool queued = m_dbWorker.PostUserTask(
		[this, generation, countGeneration, callbackState](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			BookCountResult callResult = bookRepo.Count();

			this->PostTask(
				[this, generation, countGeneration, result = std::move(callResult), callbackState]() mutable {
					if (generation != m_generation)
					{
						TB_LOG_CORE_DBG("BookStore::FetchCount - Discarding stale result (task generation: {}, current: {}).", generation, m_generation);
						return;
					}

					if (m_inFlight > 0) --m_inFlight;
					if (!result.error)
					{
						if (countGeneration == m_countRequestGeneration)
						{
							m_totalCount = result.count;
							TB_LOG_CORE_DBG("BookStore::FetchCount - Updated total book count to {}.", m_totalCount);
						}
					}
					else
					{
						TB_LOG_CORE_ERR("BookStore::FetchCount - Failed to fetch book count: {}", result.error_message);
					}

					if (*callbackState)
					{
						(*callbackState)(result);
					}
				}
			);
		}
	);
	if (!queued)
	{
		PostTask([this, generation, callbackState]() {
			if (generation != m_generation) return;
			if (m_inFlight > 0) --m_inFlight;
			BookCountResult result{};
			result.error = true;
			result.error_message = "The database task queue is full. Please try again.";
			if (*callbackState) (*callbackState)(result);
		});
	}
	else
	{
		m_countRequestGeneration = countGeneration;
	}
}

void BookStore::SelectBook(const tb::dto::Book& book)
{
	++m_selectionRequestGeneration;
	m_selectedBook = book;
	TB_LOG_CORE_TRC("BookStore::SelectBook - Selected book '{}' (GUID: {}).", book.name, book.guid);
}

void BookStore::ClearSelectedBook() noexcept
{
	++m_selectionRequestGeneration;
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
	return m_inFlight > 0;
}

void BookStore::ResetStore()
{
	++m_generation;
	++m_listRequestGeneration;
	++m_countRequestGeneration;
	++m_selectionRequestGeneration;
	ClearTasks();
	m_books.clear();
	m_bookIndexByGuid.clear();
	m_selectedBook.reset();
	m_totalCount = 0;
	m_inFlight = 0;
	TB_LOG_CORE_INF("BookStore::ResetStore - Store reset (new generation: {}).", m_generation);
}

void BookStore::RebuildBookIndex()
{
	m_bookIndexByGuid.clear();
	m_bookIndexByGuid.reserve(m_books.size());
	for (std::size_t index = 0; index < m_books.size(); ++index)
	{
		m_bookIndexByGuid.emplace(m_books[index].guid, index);
	}
}

} // ns tb::ui