#ifndef TB_UI_STORES_TRANSACTION_STORE_HPP
#define TB_UI_STORES_TRANSACTION_STORE_HPP

#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/Transaction.hpp"
#include "core/models/dto/TransactionItem.hpp"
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

class TransactionStore : public tb::ui::GenericStore
{
public:
	using TransactionResult = tb::dto::DataResult<tb::dto::Transaction>;
	using TransactionListResult = tb::dto::SlicedDataResult<tb::dto::Transaction>;
	using TransactionCountResult = tb::dto::DataCountResult;
	using DeleteTransactionResult = tb::dto::EmptyDataResult;

	using TransactionItemResult = tb::dto::DataResult<tb::dto::TransactionItem>;
	using TransactionItemListResult = tb::dto::SlicedDataResult<tb::dto::TransactionItem>;
	using TransactionItemCountResult = tb::dto::DataCountResult;

	template<typename Result>
	using TransactionCallback = std::function<void(const Result&)>;

	TransactionStore(tb::db::DatabaseWorker& db_worker, const BookStore& book_store);

	// Transaction CRUD Operations (scoped to the active book)
	void CreateTransaction(tb::dto::CreateTransactionCommand command, TransactionCallback<TransactionResult> callback);
	void UpdateTransaction(const tb::dto::UpdateTransactionCommand& command, TransactionCallback<TransactionResult> callback);
	void DeleteTransaction(const std::string& guid, TransactionCallback<DeleteTransactionResult> callback);
	void GetTransaction(const std::string& guid, TransactionCallback<TransactionResult> callback);

	// Lazy-loaded Transaction Pagination
	void GetPage(
		std::uint32_t page_index,
		std::uint32_t page_size,
		TransactionCallback<TransactionListResult> callback,
		tb::dto::QueryTransactionCommand filter = {},
		bool force_refresh = false
	);

	// Transaction Item Queries (scoped to the active book)
	void GetTransactionItem(const std::string& guid, TransactionCallback<TransactionItemResult> callback);
	void GetItemPage(
		std::uint32_t page_index,
		std::uint32_t page_size,
		TransactionCallback<TransactionItemListResult> callback,
		tb::dto::QueryTransactionItemCommand filter = {},
		bool force_refresh = false
	);

	void Refresh(TransactionCallback<DeleteTransactionResult> callback = nullptr);
	void InvalidateCache();

	[[nodiscard]] std::uint64_t GetTotalCount() const noexcept;
	[[nodiscard]] std::uint32_t GetTotalPages(std::uint32_t page_size) const noexcept;
	[[nodiscard]] bool HasTotalCount() const noexcept;

	[[nodiscard]] std::uint64_t GetTotalItemCount() const noexcept;
	[[nodiscard]] std::uint32_t GetTotalItemPages(std::uint32_t page_size) const noexcept;
	[[nodiscard]] bool HasTotalItemCount() const noexcept;

protected:
	void ResetStore() override;

private:
	void SyncActiveBook();
	void InvalidateTransactionCache();
	void InvalidateItemCache();

	[[nodiscard]] bool HasValidCountForActiveBook() const noexcept;
	[[nodiscard]] bool HasValidItemCountForActiveBook() const noexcept;

	[[nodiscard]] static bool AreFiltersEqual(
		const tb::dto::QueryTransactionCommand& lhs,
		const tb::dto::QueryTransactionCommand& rhs
	) noexcept;

	[[nodiscard]] static bool AreItemFiltersEqual(
		const tb::dto::QueryTransactionItemCommand& lhs,
		const tb::dto::QueryTransactionItemCommand& rhs
	) noexcept;

	[[nodiscard]] std::optional<std::vector<tb::dto::Transaction>> TryBuildPageFromCache(
		std::uint32_t offset,
		std::uint32_t page_size
	) const;

	[[nodiscard]] std::optional<std::vector<tb::dto::TransactionItem>> TryBuildItemPageFromCache(
		std::uint32_t offset,
		std::uint32_t page_size
	) const;

	tb::db::DatabaseWorker& m_dbWorker;
	const BookStore& m_bookStore;

	std::string m_cachedBookGuid;

	std::unordered_map<std::uint32_t, tb::dto::Transaction> m_cachedTransactions;
	std::optional<std::uint64_t> m_totalCount;
	tb::dto::QueryTransactionCommand m_activeFilter{};
	std::uint64_t m_transactionGeneration{ 0 };

	std::unordered_map<std::uint32_t, tb::dto::TransactionItem> m_cachedItems;
	std::optional<std::uint64_t> m_totalItemCount;
	tb::dto::QueryTransactionItemCommand m_activeItemFilter{};
	std::uint64_t m_itemGeneration{ 0 };
}; // cl TransactionStore

} // ns tb::ui

#endif