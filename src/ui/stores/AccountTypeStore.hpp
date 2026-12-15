#ifndef TB_UI_STORES_ACCOUNT_TYPE_STORE_HPP
#define TB_UI_STORES_ACCOUNT_TYPE_STORE_HPP

#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/AccountType.hpp"
#include "ui/stores/GenericStore.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tb::ui
{

class AccountTypeStore : public tb::ui::GenericStore
{
public:
	using AccountTypeResult = tb::dto::DataResult<tb::dto::AccountType>;
	using AccountTypeListResult = tb::dto::SlicedDataResult<tb::dto::AccountType>;
	using AccountTypeCountResult = tb::dto::DataCountResult;
	using RefreshAccountTypeResult = tb::dto::EmptyDataResult;

	template<typename Result>
	using AccountTypeCallback = std::function<void(const Result&)>;

	explicit AccountTypeStore(tb::db::DatabaseWorker& db_worker);

	void GetAccountType(
		const std::string& guid,
		AccountTypeCallback<AccountTypeResult> callback,
		const std::string& language_iso_code = {}
	);

	void GetPage(
		std::uint32_t page_index,
		std::uint32_t page_size,
		AccountTypeCallback<AccountTypeListResult> callback,
		tb::dto::QueryAccountTypeCommand filter = {},
		bool force_refresh = false
	);

	void Refresh(AccountTypeCallback<RefreshAccountTypeResult> callback = nullptr);
	void InvalidateCache();

	[[nodiscard]] std::uint64_t GetTotalCount() const noexcept;
	[[nodiscard]] std::uint32_t GetTotalPages(std::uint32_t page_size) const noexcept;
	[[nodiscard]] bool HasTotalCount() const noexcept;

protected:
	void ResetStore() override;

private:
	[[nodiscard]] static bool AreFiltersEqual(
		const tb::dto::QueryAccountTypeCommand& lhs,
		const tb::dto::QueryAccountTypeCommand& rhs
	) noexcept;

	[[nodiscard]] std::optional<std::vector<tb::dto::AccountType>> TryBuildPageFromCache(
		std::uint32_t offset,
		std::uint32_t page_size
	) const;

	tb::db::DatabaseWorker& m_dbWorker;

	std::unordered_map<std::uint32_t, tb::dto::AccountType> m_cachedAccountTypes;
	std::optional<std::uint64_t> m_totalCount;
	tb::dto::QueryAccountTypeCommand m_activeFilter{};
	std::uint64_t m_generation{ 0 };
}; // cl AccountTypeStore

} // ns tb::ui

#endif