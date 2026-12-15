#include "core/db/repo/TransactionItemRepository.hpp"
#include "core/db/repo/TransactionRepository.hpp"
#include "ui/stores/TransactionStore.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <utility>

namespace tb::ui
{

TransactionStore::TransactionStore(tb::db::DatabaseWorker& db_worker, const BookStore& book_store)
	: m_dbWorker(db_worker)
	, m_bookStore(book_store)
{
}

void TransactionStore::CreateTransaction(
	tb::dto::CreateTransactionCommand command,
	TransactionCallback<TransactionResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		TransactionResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	command.book_guid = activeBook->guid;
	const auto generation = m_transactionGeneration;

	m_dbWorker.PostUserTask(
		[this, generation, command = std::move(command), ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto trxRepo = tb::db::TransactionRepository(session.Session());
			auto result = trxRepo.Create(command);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_transactionGeneration && !result.error)
					{
						InvalidateCache();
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

void TransactionStore::UpdateTransaction(
	const tb::dto::UpdateTransactionCommand& command,
	TransactionCallback<TransactionResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		TransactionResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_transactionGeneration;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, command = command, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto trxRepo = tb::db::TransactionRepository(session.Session());

			auto existing = trxRepo.GetOne(command.guid);
			if (existing.error)
			{
				this->PostTask([result = std::move(existing), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			if (existing.data.book_guid != activeBookGuid)
			{
				TransactionResult scopeError;
				scopeError.error = true;
				scopeError.error_message = "The requested transaction does not belong to the active book.";
				this->PostTask([result = std::move(scopeError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			auto result = trxRepo.Update(command);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_transactionGeneration && !result.error)
					{
						InvalidateCache();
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

void TransactionStore::DeleteTransaction(
	const std::string& guid,
	TransactionCallback<DeleteTransactionResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		DeleteTransactionResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_transactionGeneration;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, guid = guid, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto trxRepo = tb::db::TransactionRepository(session.Session());

			auto existing = trxRepo.GetOne(guid);
			if (existing.error)
			{
				DeleteTransactionResult lookupError;
				lookupError.error = true;
				lookupError.error_message = std::move(existing.error_message);
				this->PostTask([result = std::move(lookupError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			if (existing.data.book_guid != activeBookGuid)
			{
				DeleteTransactionResult scopeError;
				scopeError.error = true;
				scopeError.error_message = "The requested transaction does not belong to the active book.";
				this->PostTask([result = std::move(scopeError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			auto result = trxRepo.Delete(guid);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_transactionGeneration && !result.error)
					{
						InvalidateCache();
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

void TransactionStore::GetTransaction(const std::string& guid, TransactionCallback<TransactionResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		TransactionResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	for (const auto& [offset, trx] : m_cachedTransactions)
	{
		if (trx.guid == guid)
		{
			TransactionResult cachedResult;
			cachedResult.data = trx;
			PostTask([result = std::move(cachedResult), ui_callback = std::move(callback)]() mutable {
				if (ui_callback) ui_callback(result);
				});
			return;
		}
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_transactionGeneration;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, guid = guid, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto trxRepo = tb::db::TransactionRepository(session.Session());
			auto result = trxRepo.GetOne(guid);

			if (!result.error && result.data.book_guid != activeBookGuid)
			{
				result.data = {};
				result.error = true;
				result.error_message = "The requested transaction does not belong to the active book.";
			}

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_transactionGeneration && !result.error)
					{
						for (auto& [offset, cached] : m_cachedTransactions)
						{
							if (cached.guid == result.data.guid)
							{
								cached = result.data;
								break;
							}
						}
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

void TransactionStore::GetPage(
	std::uint32_t page_index,
	std::uint32_t page_size,
	TransactionCallback<TransactionListResult> callback,
	tb::dto::QueryTransactionCommand filter,
	bool force_refresh)
{
	SyncActiveBook();

	if (page_size == 0)
	{
		TransactionListResult emptyResult;
		PostTask([result = std::move(emptyResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		TransactionListResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	filter.book_guid = activeBook->guid;
	filter.offset = page_index * page_size;
	filter.limit = page_size;

	if (force_refresh || !AreFiltersEqual(filter, m_activeFilter))
	{
		InvalidateTransactionCache();
		m_activeFilter = filter;
	}

	if (auto cachedSlice = TryBuildPageFromCache(filter.offset, page_size))
	{
		TransactionListResult result;
		result.offset = filter.offset;
		result.data = std::move(*cachedSlice);

		PostTask([result = std::move(result), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto generation = m_transactionGeneration;
	const bool needCount = !m_totalCount.has_value();

	m_dbWorker.PostUserTask(
		[this, generation, filter, needCount, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto trxRepo = tb::db::TransactionRepository(session.Session());

			std::optional<TransactionCountResult> countResult;
			if (needCount)
			{
				countResult = trxRepo.Count(filter);
			}

			auto sliceResult = trxRepo.GetMany(filter);

			this->PostTask(
				[this, generation, offset = filter.offset, countResult = std::move(countResult), sliceResult = std::move(sliceResult), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_transactionGeneration)
					{
						if (countResult && !countResult->error)
						{
							m_totalCount = countResult->count;
						}

						if (!sliceResult.error)
						{
							for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(sliceResult.data.size()); ++i)
							{
								m_cachedTransactions[offset + i] = sliceResult.data[i];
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

void TransactionStore::GetTransactionItem(
	const std::string& guid,
	TransactionCallback<TransactionItemResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		TransactionItemResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	for (const auto& [offset, item] : m_cachedItems)
	{
		if (item.guid == guid)
		{
			TransactionItemResult cachedResult;
			cachedResult.data = item;
			PostTask([result = std::move(cachedResult), ui_callback = std::move(callback)]() mutable {
				if (ui_callback) ui_callback(result);
				});
			return;
		}
	}

	// Fall back to nested items already loaded with cached transaction headers.
	for (const auto& [offset, trx] : m_cachedTransactions)
	{
		for (const auto& item : trx.items)
		{
			if (item.guid == guid)
			{
				TransactionItemResult cachedResult;
				cachedResult.data = item;
				PostTask([result = std::move(cachedResult), ui_callback = std::move(callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}
		}
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_itemGeneration;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, guid = guid, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto itemRepo = tb::db::TransactionItemRepository(session.Session());
			auto result = itemRepo.GetOne(guid);

			if (!result.error && result.data.book_guid != activeBookGuid)
			{
				result.data = {};
				result.error = true;
				result.error_message = "The requested transaction item does not belong to the active book.";
			}

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_itemGeneration && !result.error)
					{
						for (auto& [offset, cached] : m_cachedItems)
						{
							if (cached.guid == result.data.guid)
							{
								cached = result.data;
								break;
							}
						}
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

void TransactionStore::GetItemPage(
	std::uint32_t page_index,
	std::uint32_t page_size,
	TransactionCallback<TransactionItemListResult> callback,
	tb::dto::QueryTransactionItemCommand filter,
	bool force_refresh)
{
	SyncActiveBook();

	if (page_size == 0)
	{
		TransactionItemListResult emptyResult;
		PostTask([result = std::move(emptyResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		TransactionItemListResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	filter.book_guid = activeBook->guid;
	filter.offset = page_index * page_size;
	filter.limit = page_size;

	if (force_refresh || !AreItemFiltersEqual(filter, m_activeItemFilter))
	{
		InvalidateItemCache();
		m_activeItemFilter = filter;
	}

	if (auto cachedSlice = TryBuildItemPageFromCache(filter.offset, page_size))
	{
		TransactionItemListResult result;
		result.offset = filter.offset;
		result.data = std::move(*cachedSlice);

		PostTask([result = std::move(result), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto generation = m_itemGeneration;
	const bool needCount = !m_totalItemCount.has_value();

	m_dbWorker.PostUserTask(
		[this, generation, filter, needCount, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto itemRepo = tb::db::TransactionItemRepository(session.Session());

			std::optional<TransactionItemCountResult> countResult;
			if (needCount)
			{
				countResult = itemRepo.Count(filter);
			}

			auto sliceResult = itemRepo.GetMany(filter);

			this->PostTask(
				[this, generation, offset = filter.offset, countResult = std::move(countResult), sliceResult = std::move(sliceResult), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_itemGeneration)
					{
						if (countResult && !countResult->error)
						{
							m_totalItemCount = countResult->count;
						}

						if (!sliceResult.error)
						{
							for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(sliceResult.data.size()); ++i)
							{
								m_cachedItems[offset + i] = sliceResult.data[i];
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

void TransactionStore::Refresh(TransactionCallback<DeleteTransactionResult> callback)
{
	SyncActiveBook();
	InvalidateCache();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		DeleteTransactionResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	m_activeFilter.book_guid = activeBook->guid;
	m_activeItemFilter.book_guid = activeBook->guid;

	const auto trxFilter = m_activeFilter;
	const auto itemFilter = m_activeItemFilter;
	const auto trxGeneration = m_transactionGeneration;
	const auto itemGeneration = m_itemGeneration;

	m_dbWorker.PostUserTask(
		[this, trxGeneration, itemGeneration, trxFilter, itemFilter, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto trxRepo = tb::db::TransactionRepository(session.Session());
			auto itemRepo = tb::db::TransactionItemRepository(session.Session());

			auto trxCountResult = trxRepo.Count(trxFilter);
			auto itemCountResult = itemRepo.Count(itemFilter);

			DeleteTransactionResult result;
			if (trxCountResult.error)
			{
				result.error = true;
				result.error_message = std::move(trxCountResult.error_message);
			}
			else if (itemCountResult.error)
			{
				result.error = true;
				result.error_message = std::move(itemCountResult.error_message);
			}

			this->PostTask(
				[this, trxGeneration, itemGeneration, trxCount = trxCountResult.count, itemCount = itemCountResult.count, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (!result.error)
					{
						if (trxGeneration == m_transactionGeneration)
						{
							m_totalCount = trxCount;
						}
						if (itemGeneration == m_itemGeneration)
						{
							m_totalItemCount = itemCount;
						}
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

void TransactionStore::InvalidateCache()
{
	// Transactions and items share persistence lifecycles, so mutations invalidate both caches together.
	InvalidateTransactionCache();
	InvalidateItemCache();
}

void TransactionStore::InvalidateTransactionCache()
{
	m_cachedTransactions.clear();
	m_totalCount.reset();
	++m_transactionGeneration;
}

void TransactionStore::InvalidateItemCache()
{
	m_cachedItems.clear();
	m_totalItemCount.reset();
	++m_itemGeneration;
}

std::uint64_t TransactionStore::GetTotalCount() const noexcept
{
	return HasValidCountForActiveBook() ? *m_totalCount : 0;
}

std::uint32_t TransactionStore::GetTotalPages(std::uint32_t page_size) const noexcept
{
	if (page_size == 0 || !HasValidCountForActiveBook() || *m_totalCount == 0)
	{
		return 0;
	}

	return static_cast<std::uint32_t>((*m_totalCount + page_size - 1) / page_size);
}

bool TransactionStore::HasTotalCount() const noexcept
{
	return HasValidCountForActiveBook();
}

std::uint64_t TransactionStore::GetTotalItemCount() const noexcept
{
	return HasValidItemCountForActiveBook() ? *m_totalItemCount : 0;
}

std::uint32_t TransactionStore::GetTotalItemPages(std::uint32_t page_size) const noexcept
{
	if (page_size == 0 || !HasValidItemCountForActiveBook() || *m_totalItemCount == 0)
	{
		return 0;
	}

	return static_cast<std::uint32_t>((*m_totalItemCount + page_size - 1) / page_size);
}

bool TransactionStore::HasTotalItemCount() const noexcept
{
	return HasValidItemCountForActiveBook();
}

void TransactionStore::SyncActiveBook()
{
	const auto& activeBook = m_bookStore.GetActiveBook();
	const std::string currentGuid = activeBook.has_value() ? activeBook->guid : std::string{};

	if (currentGuid != m_cachedBookGuid)
	{
		InvalidateCache();
		m_activeFilter = {};
		m_activeItemFilter = {};
		m_cachedBookGuid = currentGuid;
	}
}

bool TransactionStore::HasValidCountForActiveBook() const noexcept
{
	const auto& activeBook = m_bookStore.GetActiveBook();
	return m_totalCount.has_value() && activeBook.has_value() && activeBook->guid == m_cachedBookGuid;
}

bool TransactionStore::HasValidItemCountForActiveBook() const noexcept
{
	const auto& activeBook = m_bookStore.GetActiveBook();
	return m_totalItemCount.has_value() && activeBook.has_value() && activeBook->guid == m_cachedBookGuid;
}

bool TransactionStore::AreFiltersEqual(
	const tb::dto::QueryTransactionCommand& lhs,
	const tb::dto::QueryTransactionCommand& rhs) noexcept
{
	return lhs.search_term == rhs.search_term &&
		lhs.book_guid == rhs.book_guid &&
		lhs.currency_guid == rhs.currency_guid &&
		lhs.account_guid == rhs.account_guid &&
		lhs.partner_guid == rhs.partner_guid &&
		lhs.product_guid == rhs.product_guid &&
		lhs.min_amount == rhs.min_amount &&
		lhs.max_amount == rhs.max_amount &&
		lhs.posted_date_from == rhs.posted_date_from &&
		lhs.posted_date_to == rhs.posted_date_to &&
		lhs.recorded_at_from == rhs.recorded_at_from &&
		lhs.recorded_at_to == rhs.recorded_at_to &&
		lhs.created_from == rhs.created_from &&
		lhs.created_to == rhs.created_to &&
		lhs.updated_from == rhs.updated_from &&
		lhs.updated_to == rhs.updated_to;
}

bool TransactionStore::AreItemFiltersEqual(
	const tb::dto::QueryTransactionItemCommand& lhs,
	const tb::dto::QueryTransactionItemCommand& rhs) noexcept
{
	return lhs.search_term == rhs.search_term &&
		lhs.book_guid == rhs.book_guid &&
		lhs.transaction_guid == rhs.transaction_guid &&
		lhs.account_guid == rhs.account_guid &&
		lhs.partner_guid == rhs.partner_guid &&
		lhs.product_guid == rhs.product_guid &&
		lhs.has_product == rhs.has_product &&
		lhs.line_number == rhs.line_number &&
		lhs.min_amount == rhs.min_amount &&
		lhs.max_amount == rhs.max_amount &&
		lhs.min_quantity == rhs.min_quantity &&
		lhs.max_quantity == rhs.max_quantity &&
		lhs.created_from == rhs.created_from &&
		lhs.created_to == rhs.created_to &&
		lhs.updated_from == rhs.updated_from &&
		lhs.updated_to == rhs.updated_to;
}

std::optional<std::vector<tb::dto::Transaction>> TransactionStore::TryBuildPageFromCache(
	std::uint32_t offset,
	std::uint32_t page_size) const
{
	if (!m_totalCount.has_value())
	{
		return std::nullopt;
	}

	if (offset >= *m_totalCount)
	{
		return std::vector<tb::dto::Transaction>{};
	}

	const auto remaining = *m_totalCount - offset;
	const auto expectedCount = static_cast<std::uint32_t>(std::min<std::uint64_t>(page_size, remaining));

	std::vector<tb::dto::Transaction> page;
	page.reserve(expectedCount);

	for (std::uint32_t i = 0; i < expectedCount; ++i)
	{
		const auto it = m_cachedTransactions.find(offset + i);
		if (it == m_cachedTransactions.end())
		{
			return std::nullopt;
		}
		page.push_back(it->second);
	}

	return page;
}

std::optional<std::vector<tb::dto::TransactionItem>> TransactionStore::TryBuildItemPageFromCache(
	std::uint32_t offset,
	std::uint32_t page_size) const
{
	if (!m_totalItemCount.has_value())
	{
		return std::nullopt;
	}

	if (offset >= *m_totalItemCount)
	{
		return std::vector<tb::dto::TransactionItem>{};
	}

	const auto remaining = *m_totalItemCount - offset;
	const auto expectedCount = static_cast<std::uint32_t>(std::min<std::uint64_t>(page_size, remaining));

	std::vector<tb::dto::TransactionItem> page;
	page.reserve(expectedCount);

	for (std::uint32_t i = 0; i < expectedCount; ++i)
	{
		const auto it = m_cachedItems.find(offset + i);
		if (it == m_cachedItems.end())
		{
			return std::nullopt;
		}
		page.push_back(it->second);
	}

	return page;
}

void TransactionStore::ResetStore()
{
	ClearTasks();
	InvalidateCache();
	m_activeFilter = {};
	m_activeItemFilter = {};
	m_cachedBookGuid.clear();
	TB_LOG_CORE_INF("TransactionStore::ResetStore - Store reset");
}

} // ns tb::ui