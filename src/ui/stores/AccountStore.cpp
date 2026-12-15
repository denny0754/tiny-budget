#include "core/db/repo/AccountRepository.hpp"
#include "ui/stores/AccountStore.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <utility>

namespace tb::ui
{

AccountStore::AccountStore(tb::db::DatabaseWorker& db_worker, const BookStore& book_store)
	: m_dbWorker(db_worker)
	, m_bookStore(book_store)
{
}

void AccountStore::CreateAccount(tb::dto::CreateAccountCommand command, AccountCallback<AccountResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		AccountResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	command.book_guid = activeBook->guid;
	const auto generation = m_generation;
	const std::string languageIsoCode = m_activeFilter.language_iso_code;

	m_dbWorker.PostUserTask(
		[this, generation, languageIsoCode, command = std::move(command), ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto accountRepo = tb::db::AccountRepository(session.Session());
			auto result = accountRepo.Create(command, languageIsoCode);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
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

void AccountStore::UpdateAccount(const tb::dto::UpdateAccountCommand& command, AccountCallback<AccountResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		AccountResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_generation;
	const std::string languageIsoCode = m_activeFilter.language_iso_code;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, languageIsoCode, command = command, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto accountRepo = tb::db::AccountRepository(session.Session());

			auto existing = accountRepo.GetOne(command.guid, languageIsoCode);
			if (existing.error)
			{
				this->PostTask([result = std::move(existing), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			if (existing.data.book_guid != activeBookGuid)
			{
				AccountResult scopeError;
				scopeError.error = true;
				scopeError.error_message = "The requested account does not belong to the active book.";
				this->PostTask([result = std::move(scopeError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			auto result = accountRepo.Update(command, languageIsoCode);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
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

void AccountStore::DeleteAccount(const std::string& guid, AccountCallback<DeleteAccountResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		DeleteAccountResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, guid = guid, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto accountRepo = tb::db::AccountRepository(session.Session());

			auto existing = accountRepo.GetOne(guid);
			if (existing.error)
			{
				DeleteAccountResult lookupError;
				lookupError.error = true;
				lookupError.error_message = std::move(existing.error_message);
				this->PostTask([result = std::move(lookupError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			if (existing.data.book_guid != activeBookGuid)
			{
				DeleteAccountResult scopeError;
				scopeError.error = true;
				scopeError.error_message = "The requested account does not belong to the active book.";
				this->PostTask([result = std::move(scopeError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			auto result = accountRepo.Delete(guid);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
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

void AccountStore::GetAccount(
	const std::string& guid,
	AccountCallback<AccountResult> callback,
	const std::string& language_iso_code)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		AccountResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	if (m_activeFilter.language_iso_code == language_iso_code)
	{
		for (const auto& [offset, account] : m_cachedAccounts)
		{
			if (account.guid == guid)
			{
				AccountResult cachedResult;
				cachedResult.data = account;
				PostTask([result = std::move(cachedResult), ui_callback = std::move(callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}
		}
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, guid = guid, language_iso_code, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto accountRepo = tb::db::AccountRepository(session.Session());
			auto result = accountRepo.GetOne(guid, language_iso_code);

			if (!result.error && result.data.book_guid != activeBookGuid)
			{
				result.data = {};
				result.error = true;
				result.error_message = "The requested account does not belong to the active book.";
			}

			this->PostTask(
				[this, generation, language_iso_code, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error && m_activeFilter.language_iso_code == language_iso_code)
					{
						for (auto& [offset, cached] : m_cachedAccounts)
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

void AccountStore::GetPage(
	std::uint32_t page_index,
	std::uint32_t page_size,
	AccountCallback<AccountListResult> callback,
	tb::dto::QueryAccountCommand filter,
	bool force_refresh)
{
	SyncActiveBook();

	if (page_size == 0)
	{
		AccountListResult emptyResult;
		PostTask([result = std::move(emptyResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		AccountListResult errorResult;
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
		InvalidateCache();
		m_activeFilter = filter;
	}

	if (auto cachedSlice = TryBuildPageFromCache(filter.offset, page_size))
	{
		AccountListResult result;
		result.offset = filter.offset;
		result.data = std::move(*cachedSlice);

		PostTask([result = std::move(result), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto generation = m_generation;
	const bool needCount = !m_totalCount.has_value();

	m_dbWorker.PostUserTask(
		[this, generation, filter, needCount, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto accountRepo = tb::db::AccountRepository(session.Session());

			std::optional<AccountCountResult> countResult;
			if (needCount)
			{
				countResult = accountRepo.Count(filter);
			}

			auto sliceResult = accountRepo.GetMany(filter);

			this->PostTask(
				[this, generation, offset = filter.offset, countResult = std::move(countResult), sliceResult = std::move(sliceResult), ui_callback = std::move(ui_callback)]() mutable {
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
								m_cachedAccounts[offset + i] = sliceResult.data[i];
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

void AccountStore::Refresh(AccountCallback<DeleteAccountResult> callback)
{
	SyncActiveBook();
	InvalidateCache();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		DeleteAccountResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	m_activeFilter.book_guid = activeBook->guid;
	const auto filter = m_activeFilter;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, filter, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto accountRepo = tb::db::AccountRepository(session.Session());
			auto countResult = accountRepo.Count(filter);

			DeleteAccountResult result;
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

void AccountStore::InvalidateCache()
{
	m_cachedAccounts.clear();
	m_totalCount.reset();
	++m_generation;
}

std::uint64_t AccountStore::GetTotalCount() const noexcept
{
	return HasValidCountForActiveBook() ? *m_totalCount : 0;
}

std::uint32_t AccountStore::GetTotalPages(std::uint32_t page_size) const noexcept
{
	if (page_size == 0 || !HasValidCountForActiveBook() || *m_totalCount == 0)
	{
		return 0;
	}

	return static_cast<std::uint32_t>((*m_totalCount + page_size - 1) / page_size);
}

bool AccountStore::HasTotalCount() const noexcept
{
	return HasValidCountForActiveBook();
}

void AccountStore::SyncActiveBook()
{
	const auto& activeBook = m_bookStore.GetActiveBook();
	const std::string currentGuid = activeBook.has_value() ? activeBook->guid : std::string{};

	if (currentGuid != m_cachedBookGuid)
	{
		InvalidateCache();
		m_activeFilter = {};
		m_cachedBookGuid = currentGuid;
	}
}

bool AccountStore::HasValidCountForActiveBook() const noexcept
{
	const auto& activeBook = m_bookStore.GetActiveBook();
	return m_totalCount.has_value() && activeBook.has_value() && activeBook->guid == m_cachedBookGuid;
}

bool AccountStore::AreFiltersEqual(
	const tb::dto::QueryAccountCommand& lhs,
	const tb::dto::QueryAccountCommand& rhs) noexcept
{
	return lhs.book_guid == rhs.book_guid &&
		lhs.account_type_guid == rhs.account_type_guid &&
		lhs.search_term == rhs.search_term &&
		lhs.language_iso_code == rhs.language_iso_code;
}

std::optional<std::vector<tb::dto::Account>> AccountStore::TryBuildPageFromCache(
	std::uint32_t offset,
	std::uint32_t page_size) const
{
	if (!m_totalCount.has_value())
	{
		return std::nullopt;
	}

	if (offset >= *m_totalCount)
	{
		return std::vector<tb::dto::Account>{};
	}

	const auto remaining = *m_totalCount - offset;
	const auto expectedCount = static_cast<std::uint32_t>(std::min<std::uint64_t>(page_size, remaining));

	std::vector<tb::dto::Account> page;
	page.reserve(expectedCount);

	for (std::uint32_t i = 0; i < expectedCount; ++i)
	{
		const auto it = m_cachedAccounts.find(offset + i);
		if (it == m_cachedAccounts.end())
		{
			return std::nullopt;
		}
		page.push_back(it->second);
	}

	return page;
}

void AccountStore::ResetStore()
{
	ClearTasks();
	InvalidateCache();
	m_activeFilter = {};
	m_cachedBookGuid.clear();
	TB_LOG_CORE_INF("AccountStore::ResetStore - Store reset");
}

} // ns tb::ui