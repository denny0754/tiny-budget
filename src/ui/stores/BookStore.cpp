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

void BookStore::CreateBook(const tb::dto::CreateBookCommand& book_data, BookCallback<BookResult> callback)
{
	TB_LOG_CORE_TRC("BookStore::CreateBook: Posted");
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, book_data = book_data, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			auto result = bookRepo.Create(book_data);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						OnBookCreated(result.data);
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void BookStore::UpdateBook(const tb::dto::UpdateBookCommand& book_data, BookCallback<BookResult> callback)
{
	TB_LOG_CORE_TRC("BookStore::UpdateBook: Posted");
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, book_data = book_data, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			auto result = bookRepo.Update(book_data);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						OnBookUpdated(result.data);
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void BookStore::DeleteBook(const std::string& guid, BookCallback<DeleteBookResult> callback)
{
	TB_LOG_CORE_TRC("BookStore::DeleteBook: Posted");
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, guid = guid, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			auto result = bookRepo.Delete(guid);

			this->PostTask(
				[this, generation, guid = std::move(guid), result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						OnBookDeleted(guid);
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void BookStore::GetBook(const std::string& guid, BookCallback<BookResult> callback)
{
	for (const auto& [offset, book] : m_cachedBooks)
	{
		if (book.guid == guid)
		{
			BookResult cachedResult;
			cachedResult.data = book;
			PostTask([result = std::move(cachedResult), ui_callback = std::move(callback)]() mutable {
				if (ui_callback)
				{
					ui_callback(result);
				}
				});
			return;
		}
	}

	const auto generation = m_generation;
	m_dbWorker.PostUserTask(
		[this, generation, guid = guid, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			auto result = bookRepo.GetOne(guid);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						OnBookUpdated(result.data);
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void BookStore::SetActiveBook(const tb::dto::Book& book)
{
	m_activeBook = book;
}

void BookStore::ClearActiveBook() noexcept
{
	m_activeBook.reset();
}

const std::optional<tb::dto::Book>& BookStore::GetActiveBook() const noexcept
{
	return m_activeBook;
}

bool BookStore::HasActiveBook() const noexcept
{
	return m_activeBook.has_value();
}

bool BookStore::IsActiveBook(const std::string& guid) const noexcept
{
	return m_activeBook.has_value() && m_activeBook->guid == guid;
}

void BookStore::GetPage(
	std::uint32_t page_index,
	std::uint32_t page_size,
	BookCallback<BookListResult> callback,
	const std::string& search_term,
	bool force_refresh)
{
	if (page_size == 0)
	{
		BookListResult emptyResult;
		PostTask([result = std::move(emptyResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback)
			{
				ui_callback(result);
			}
			});
		return;
	}

	if (force_refresh || search_term != m_activeSearchTerm)
	{
		InvalidateCache();
		m_activeSearchTerm = search_term;
	}

	const std::uint32_t offset = page_index * page_size;

	if (auto cachedSlice = TryBuildPageFromCache(offset, page_size))
	{
		BookListResult result;
		result.offset = offset;
		result.data = std::move(*cachedSlice);

		PostTask([result = std::move(result), ui_callback = std::move(callback)]() mutable {
			if (ui_callback)
			{
				ui_callback(result);
			}
			});
		return;
	}

	const auto generation = m_generation;
	const bool needCount = !m_totalCount.has_value();

	m_dbWorker.PostUserTask(
		[this, generation, offset, page_size, search_term, needCount, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());

			std::optional<BookCountResult> countResult;
			if (needCount)
			{
				countResult = bookRepo.Count();
			}

			tb::dto::QueryBookCommand query;
			query.offset = offset;
			query.limit = page_size;
			query.search_term = search_term;

			auto sliceResult = bookRepo.GetMany(query);

			this->PostTask(
				[this, generation, offset, search_term, countResult = std::move(countResult), sliceResult = std::move(sliceResult), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation)
					{
						if (countResult && !countResult->error)
						{
							m_totalCount = countResult->count;
						}

						if (!sliceResult.error)
						{
							for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(sliceResult.data.size()); ++i)
							{
								m_cachedBooks[offset + i] = sliceResult.data[i];
							}

							// When a search filter is active, Count() reflects total unfiltered rows;
							// if fewer items than requested were returned, we know the exact filtered total.
							if (!search_term.empty() && sliceResult.data.size() < sliceResult.offset + sliceResult.data.size())
							{
								m_totalCount = offset + sliceResult.data.size();
							}
						}
					}

					if (ui_callback)
					{
						ui_callback(sliceResult);
					}
				}
			);
		}
	);
}

void BookStore::Refresh(BookCallback<DeleteBookResult> callback)
{
	InvalidateCache();
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto bookRepo = tb::db::BookRepository(session.Session());
			auto countResult = bookRepo.Count();

			DeleteBookResult result;
			result.error = countResult.error;
			result.error_message = std::move(countResult.error_message);

			this->PostTask(
				[this, generation, count = countResult.count, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						m_totalCount = count;
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void BookStore::InvalidateCache()
{
	m_cachedBooks.clear();
	m_totalCount.reset();
	++m_generation;
}

std::uint64_t BookStore::GetTotalCount() const noexcept
{
	return m_totalCount.value_or(0);
}

std::uint32_t BookStore::GetTotalPages(std::uint32_t page_size) const noexcept
{
	if (page_size == 0 || !m_totalCount.has_value() || *m_totalCount == 0)
	{
		return 0;
	}

	return static_cast<std::uint32_t>((*m_totalCount + page_size - 1) / page_size);
}

bool BookStore::HasTotalCount() const noexcept
{
	return m_totalCount.has_value();
}

void BookStore::OnBookCreated(const tb::dto::Book& book)
{
	if (!m_activeSearchTerm.empty())
	{
		// Cannot determine if the new record matches the active DB search filter locally.
		InvalidateCache();
		return;
	}

	if (m_totalCount.has_value())
	{
		const auto newOffset = static_cast<std::uint32_t>(*m_totalCount);
		m_cachedBooks[newOffset] = book;
		++(*m_totalCount);
	}
}

void BookStore::OnBookUpdated(const tb::dto::Book& book)
{
	if (m_activeBook.has_value() && m_activeBook->guid == book.guid)
	{
		m_activeBook = book;
	}

	for (auto& [offset, cached] : m_cachedBooks)
	{
		if (cached.guid == book.guid)
		{
			cached = book;
			break;
		}
	}
}

void BookStore::OnBookDeleted(const std::string& guid)
{
	if (m_activeBook.has_value() && m_activeBook->guid == guid)
	{
		m_activeBook.reset();
	}

	std::optional<std::uint32_t> deletedOffset;
	for (const auto& [offset, cached] : m_cachedBooks)
	{
		if (cached.guid == guid)
		{
			deletedOffset = offset;
			break;
		}
	}

	if (m_totalCount.has_value() && *m_totalCount > 0)
	{
		--(*m_totalCount);
	}

	if (!deletedOffset.has_value())
	{
		// Deleting an uncached row invalidates known offsets after the unknown deletion point.
		m_cachedBooks.clear();
		return;
	}

	// Shift subsequent cached entries down by 1 to keep page offsets contiguous.
	std::unordered_map<std::uint32_t, tb::dto::Book> shifted;
	shifted.reserve(m_cachedBooks.size() - 1);

	for (auto& [offset, cached] : m_cachedBooks)
	{
		if (offset < *deletedOffset)
		{
			shifted.emplace(offset, std::move(cached));
		}
		else if (offset > *deletedOffset)
		{
			shifted.emplace(offset - 1, std::move(cached));
		}
	}

	m_cachedBooks = std::move(shifted);
}

std::optional<std::vector<tb::dto::Book>> BookStore::TryBuildPageFromCache(
	std::uint32_t offset,
	std::uint32_t page_size) const
{
	if (!m_totalCount.has_value())
	{
		return std::nullopt;
	}

	if (offset >= *m_totalCount)
	{
		return std::vector<tb::dto::Book>{};
	}

	const auto remaining = *m_totalCount - offset;
	const auto expectedCount = static_cast<std::uint32_t>(std::min<std::uint64_t>(page_size, remaining));

	std::vector<tb::dto::Book> page;
	page.reserve(expectedCount);

	for (std::uint32_t i = 0; i < expectedCount; ++i)
	{
		const auto it = m_cachedBooks.find(offset + i);
		if (it == m_cachedBooks.end())
		{
			return std::nullopt;
		}
		page.push_back(it->second);
	}

	return page;
}

void BookStore::ResetStore()
{
	ClearTasks();
	InvalidateCache();
	m_activeSearchTerm.clear();
	m_activeBook.reset();
	TB_LOG_CORE_INF("BookStore::ResetStore - Store reset");
}

} // ns tb::ui