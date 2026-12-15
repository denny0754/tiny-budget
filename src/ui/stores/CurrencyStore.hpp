#ifndef TB_UI_STORES_CURRENCY_STORE_HPP
#define TB_UI_STORES_CURRENCY_STORE_HPP

#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/Currency.hpp"
#include "ui/stores/GenericStore.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tb::ui
{

class CurrencyStore : public tb::ui::GenericStore
{
public:
	using CurrencyResult = tb::dto::DataResult<tb::dto::Currency>;
	using CurrencyListResult = tb::dto::SlicedDataResult<tb::dto::Currency>;
	using CurrencyCountResult = tb::dto::DataCountResult;
	using RefreshCurrencyResult = tb::dto::EmptyDataResult;

	template<typename Result>
	using CurrencyCallback = std::function<void(const Result&)>;

	explicit CurrencyStore(tb::db::DatabaseWorker& db_worker);

	void GetCurrency(
		const std::string& guid,
		CurrencyCallback<CurrencyResult> callback,
		const std::string& language_iso_code = {}
	);

	void GetPage(
		std::uint32_t page_index,
		std::uint32_t page_size,
		CurrencyCallback<CurrencyListResult> callback,
		tb::dto::QueryCurrencyCommand filter = {},
		bool force_refresh = false
	);

	void Refresh(CurrencyCallback<RefreshCurrencyResult> callback = nullptr);
	void InvalidateCache();

	[[nodiscard]] std::uint64_t GetTotalCount() const noexcept;
	[[nodiscard]] std::uint32_t GetTotalPages(std::uint32_t page_size) const noexcept;
	[[nodiscard]] bool HasTotalCount() const noexcept;

protected:
	void ResetStore() override;

private:
	[[nodiscard]] static bool AreFiltersEqual(
		const tb::dto::QueryCurrencyCommand& lhs,
		const tb::dto::QueryCurrencyCommand& rhs
	) noexcept;

	[[nodiscard]] std::optional<std::vector<tb::dto::Currency>> TryBuildPageFromCache(
		std::uint32_t offset,
		std::uint32_t page_size
	) const;

	tb::db::DatabaseWorker& m_dbWorker;

	std::unordered_map<std::uint32_t, tb::dto::Currency> m_cachedCurrencies;
	std::optional<std::uint64_t> m_totalCount;
	tb::dto::QueryCurrencyCommand m_activeFilter{};
	std::uint64_t m_generation{ 0 };
}; // cl CurrencyStore

} // ns tb::ui

#endif