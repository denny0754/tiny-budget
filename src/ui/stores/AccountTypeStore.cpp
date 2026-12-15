#include "core/db/repo/AccountTypeRepository.hpp"
#include "ui/stores/AccountTypeStore.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <utility>

namespace tb::ui
{

AccountTypeStore::AccountTypeStore(tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{
}

void AccountTypeStore::GetAccountType(
	const std::string& guid,
	AccountTypeCallback<AccountTypeResult> callback,
	const std::string& language_iso_code)
{
	if (m_activeFilter.language_iso_code == language_iso_code)
	{
		for (const auto& [offset, accountType] : m_cachedAccountTypes)
		{
			if (accountType.guid == guid)
			{
				AccountTypeResult cachedResult;
				cachedResult.data = accountType;
				PostTask([result = std::move(cachedResult), ui_callback = std::move(callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}
		}
	}

	const auto generation = m_generation;
	m_dbWorker.PostUserTask(
		[this, generation, guid, language_iso_code, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto accountTypeRepo = tb::db::AccountTypeRepository(session.Session());
			auto result = accountTypeRepo.GetOne(guid, language_iso_code);

			this->PostTask(
				[this, generation, language_iso_code, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error && m_activeFilter.language_iso_code == language_iso_code)
					{
						for (auto& [offset, cached] : m_cachedAccountTypes)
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

void AccountTypeStore::GetPage(
	std::uint32_t page_index,
	std::uint32_t page_size,
	AccountTypeCallback<AccountTypeListResult> callback,
	tb::dto::QueryAccountTypeCommand filter,
	bool force_refresh)
{
	if (page_size == 0)
	{
		AccountTypeListResult emptyResult;
		PostTask([result = std::move(emptyResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	filter.offset = page_index * page_size;
	filter.limit = page_size;

	if (force_refresh || !AreFiltersEqual(filter, m_activeFilter))
	{
		InvalidateCache();
		m_activeFilter = filter;
	}

	if (auto cachedSlice = TryBuildPageFromCache(filter.offset, page_size))
	{
		AccountTypeListResult result;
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
			auto accountTypeRepo = tb::db::AccountTypeRepository(session.Session());

			std::optional<AccountTypeCountResult> countResult;
			if (needCount)
			{
				countResult = accountTypeRepo.Count(filter);
			}

			auto sliceResult = accountTypeRepo.GetMany(filter);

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
								m_cachedAccountTypes[offset + i] = sliceResult.data[i];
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

void AccountTypeStore::Refresh(AccountTypeCallback<RefreshAccountTypeResult> callback)
{
	InvalidateCache();
	const auto filter = m_activeFilter;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, filter, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto accountTypeRepo = tb::db::AccountTypeRepository(session.Session());
			auto countResult = accountTypeRepo.Count(filter);

			RefreshAccountTypeResult result;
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

void AccountTypeStore::InvalidateCache()
{
	m_cachedAccountTypes.clear();
	m_totalCount.reset();
	++m_generation;
}

std::uint64_t AccountTypeStore::GetTotalCount() const noexcept
{
	return m_totalCount.value_or(0);
}

std::uint32_t AccountTypeStore::GetTotalPages(std::uint32_t page_size) const noexcept
{
	if (page_size == 0 || !m_totalCount.has_value() || *m_totalCount == 0)
	{
		return 0;
	}

	return static_cast<std::uint32_t>((*m_totalCount + page_size - 1) / page_size);
}

bool AccountTypeStore::HasTotalCount() const noexcept
{
	return m_totalCount.has_value();
}

bool AccountTypeStore::AreFiltersEqual(
	const tb::dto::QueryAccountTypeCommand& lhs,
	const tb::dto::QueryAccountTypeCommand& rhs) noexcept
{
	return lhs.search_term == rhs.search_term &&
		lhs.language_iso_code == rhs.language_iso_code;
}

std::optional<std::vector<tb::dto::AccountType>> AccountTypeStore::TryBuildPageFromCache(
	std::uint32_t offset,
	std::uint32_t page_size) const
{
	if (!m_totalCount.has_value())
	{
		return std::nullopt;
	}

	if (offset >= *m_totalCount)
	{
		return std::vector<tb::dto::AccountType>{};
	}

	const auto remaining = *m_totalCount - offset;
	const auto expectedCount = static_cast<std::uint32_t>(std::min<std::uint64_t>(page_size, remaining));

	std::vector<tb::dto::AccountType> page;
	page.reserve(expectedCount);

	for (std::uint32_t i = 0; i < expectedCount; ++i)
	{
		const auto it = m_cachedAccountTypes.find(offset + i);
		if (it == m_cachedAccountTypes.end())
		{
			return std::nullopt;
		}
		page.push_back(it->second);
	}

	return page;
}

void AccountTypeStore::ResetStore()
{
	ClearTasks();
	InvalidateCache();
	m_activeFilter = {};
	TB_LOG_CORE_INF("AccountTypeStore::ResetStore - Store reset");
}

} // ns tb::ui