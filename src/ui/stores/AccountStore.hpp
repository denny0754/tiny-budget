#ifndef TB_UI_STORES_ACCOUNT_STORE_HPP
#define TB_UI_STORES_ACCOUNT_STORE_HPP

#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/Account.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/stores/GenericStore.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tb::ui
{

class AccountStore : public tb::ui::GenericStore
{
public:
	using AccountResult = tb::dto::DataResult<tb::dto::Account>;
	using AccountListResult = tb::dto::SlicedDataResult<tb::dto::Account>;
	using AccountCountResult = tb::dto::DataCountResult;
	using DeleteAccountResult = tb::dto::EmptyDataResult;

	template<typename Result>
	using AccountCallback = std::function<void(const Result&)>;

	AccountStore(tb::db::DatabaseWorker& db_worker, const BookStore& book_store);

	// CRUD Operations (scoped to the active book)
	void CreateAccount(tb::dto::CreateAccountCommand command, AccountCallback<AccountResult> callback);
	void UpdateAccount(const tb::dto::UpdateAccountCommand& command, AccountCallback<AccountResult> callback);
	void DeleteAccount(const std::string& guid, AccountCallback<DeleteAccountResult> callback);
	void GetAccount(
		const std::string& guid,
		AccountCallback<AccountResult> callback,
		const std::string& language_iso_code = {}
	);

	// Lazy-loaded Pagination & Cache Control
	void GetPage(
		std::uint32_t page_index,
		std::uint32_t page_size,
		AccountCallback<AccountListResult> callback,
		tb::dto::QueryAccountCommand filter = {},
		bool force_refresh = false
	);

	void Refresh(AccountCallback<DeleteAccountResult> callback = nullptr);
	void InvalidateCache();

	[[nodiscard]] std::uint64_t GetTotalCount() const noexcept;
	[[nodiscard]] std::uint32_t GetTotalPages(std::uint32_t page_size) const noexcept;
	[[nodiscard]] bool HasTotalCount() const noexcept;

protected:
	void ResetStore() override;

private:
	void SyncActiveBook();
	[[nodiscard]] bool HasValidCountForActiveBook() const noexcept;

	[[nodiscard]] static bool AreFiltersEqual(
		const tb::dto::QueryAccountCommand& lhs,
		const tb::dto::QueryAccountCommand& rhs
	) noexcept;

	[[nodiscard]] std::optional<std::vector<tb::dto::Account>> TryBuildPageFromCache(
		std::uint32_t offset,
		std::uint32_t page_size
	) const;

	tb::db::DatabaseWorker& m_dbWorker;
	const BookStore& m_bookStore;

	std::string m_cachedBookGuid;
	std::unordered_map<std::uint32_t, tb::dto::Account> m_cachedAccounts;
	std::optional<std::uint64_t> m_totalCount;
	tb::dto::QueryAccountCommand m_activeFilter{};
	std::uint64_t m_generation{ 0 };
}; // cl AccountStore

} // ns tb::ui

#endif