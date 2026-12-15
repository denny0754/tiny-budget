#include "core/db/repo/CurrencyRepository.hpp"
#include "ui/stores/CurrencyStore.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <utility>

namespace tb::ui
{

CurrencyStore::CurrencyStore(tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{
}

void CurrencyStore::GetCurrency(
	const std::string& guid,
	CurrencyCallback<CurrencyResult> callback,
	const std::string& language_iso_code)
{
	if (m_activeFilter.language_iso_code == language_iso_code)
	{
		for (const auto& [offset, currency] : m_cachedCurrencies)
		{
			if (currency.guid == guid)
			{
				CurrencyResult cachedResult;
				cachedResult.data = currency;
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
			auto currencyRepo = tb::db::CurrencyRepository(session.Session());
			auto result = currencyRepo.GetOne(guid, language_iso_code);

			this->PostTask(
				[this, generation, language_iso_code, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error && m_activeFilter.language_iso_code == language_iso_code)
					{
						for (auto& [offset, cached] : m_cachedCurrencies)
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

void CurrencyStore::GetPage(
	std::uint32_t page_index,
	std::uint32_t page_size,
	CurrencyCallback<CurrencyListResult> callback,
	tb::dto::QueryCurrencyCommand filter,
	bool force_refresh)
{
	if (page_size == 0)
	{
		CurrencyListResult emptyResult;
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
		CurrencyListResult result;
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
			auto currencyRepo = tb::db::CurrencyRepository(session.Session());

			std::optional<CurrencyCountResult> countResult;
			if (needCount)
			{
				countResult = currencyRepo.Count(filter);
			}

			auto sliceResult = currencyRepo.GetMany(filter);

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
								m_cachedCurrencies[offset + i] = sliceResult.data[i];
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

void CurrencyStore::Refresh(CurrencyCallback<RefreshCurrencyResult> callback)
{
	InvalidateCache();
	const auto filter = m_activeFilter;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, filter, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto currencyRepo = tb::db::CurrencyRepository(session.Session());
			auto countResult = currencyRepo.Count(filter);

			RefreshCurrencyResult result;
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

void CurrencyStore::InvalidateCache()
{
	m_cachedCurrencies.clear();
	m_totalCount.reset();
	++m_generation;
}

std::uint64_t CurrencyStore::GetTotalCount() const noexcept
{
	return m_totalCount.value_or(0);
}

std::uint32_t CurrencyStore::GetTotalPages(std::uint32_t page_size) const noexcept
{
	if (page_size == 0 || !m_totalCount.has_value() || *m_totalCount == 0)
	{
		return 0;
	}

	return static_cast<std::uint32_t>((*m_totalCount + page_size - 1) / page_size);
}

bool CurrencyStore::HasTotalCount() const noexcept
{
	return m_totalCount.has_value();
}

bool CurrencyStore::AreFiltersEqual(
	const tb::dto::QueryCurrencyCommand& lhs,
	const tb::dto::QueryCurrencyCommand& rhs) noexcept
{
	return lhs.search_term == rhs.search_term &&
		lhs.language_iso_code == rhs.language_iso_code;
}

std::optional<std::vector<tb::dto::Currency>> CurrencyStore::TryBuildPageFromCache(
	std::uint32_t offset,
	std::uint32_t page_size) const
{
	if (!m_totalCount.has_value())
	{
		return std::nullopt;
	}

	if (offset >= *m_totalCount)
	{
		return std::vector<tb::dto::Currency>{};
	}

	const auto remaining = *m_totalCount - offset;
	const auto expectedCount = static_cast<std::uint32_t>(std::min<std::uint64_t>(page_size, remaining));

	std::vector<tb::dto::Currency> page;
	page.reserve(expectedCount);

	for (std::uint32_t i = 0; i < expectedCount; ++i)
	{
		const auto it = m_cachedCurrencies.find(offset + i);
		if (it == m_cachedCurrencies.end())
		{
			return std::nullopt;
		}
		page.push_back(it->second);
	}

	return page;
}

void CurrencyStore::ResetStore()
{
	ClearTasks();
	InvalidateCache();
	m_activeFilter = {};
	TB_LOG_CORE_INF("CurrencyStore::ResetStore - Store reset");
}

} // ns tb::ui