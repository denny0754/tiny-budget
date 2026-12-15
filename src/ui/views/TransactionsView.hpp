#ifndef TB_UI_VIEWS_TRANSACTIONS_VIEW_HPP
#define TB_UI_VIEWS_TRANSACTIONS_VIEW_HPP

#include "ui/TransactionViewData.hpp"
#include "ui/stores/AccountStore.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/stores/CurrencyStore.hpp"
#include "ui/stores/PartnerStore.hpp"
#include "ui/stores/ProductStore.hpp"
#include "ui/stores/TransactionStore.hpp"
#include "ui/views/GenericView.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace tb::ui
{

class TransactionsView : public tb::ui::GenericView
{
public:
	TransactionsView(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> data
	);

	~TransactionsView() override;

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	struct FormItemRow
	{
		std::string guid;
		std::string account_guid;
		std::string account_name;
		std::string partner_guid;
		std::string partner_name;
		std::string product_guid;
		std::string product_name;
		double amount{ 0.0 };
		double quantity{ 1.0 };
		std::array<char, 256> memo_buffer{};
	};

	enum class PickerTarget
	{
		None,
		FilterAccount,
		FilterPartner,
		FilterProduct,
		FormOffsetAccount,
		FormLineAccount,
		FormLinePartner,
		FormLineProduct
	};

	void RenderListMode();
	void RenderTransactionRow(const tb::dto::Transaction& transaction);
	void RenderViewMode();
	void RenderEditMode();
	void RenderCreateMode();
	void RenderTransactionForm(bool is_edit_mode);

	void RenderAccountPickerModal();
	void RenderPartnerPickerModal();
	void RenderProductPickerModal();

	void OpenAccountPicker(PickerTarget target, std::size_t line_index = 0);
	void OpenPartnerPicker(PickerTarget target, std::size_t line_index = 0);
	void OpenProductPicker(PickerTarget target, std::size_t line_index = 0);

	void FetchTransactionsPage(std::uint32_t page, bool force_refresh = false);
	void FetchPickerAccounts(std::uint32_t page);
	void FetchPickerPartners(std::uint32_t page);
	void FetchPickerProducts(std::uint32_t page);
	void LoadTransactionForDetail(const std::string& guid);
	void LoadFormLookups();
	void PopulateFormFromTransaction(const tb::dto::Transaction& transaction);
	void ResetFormForCreate();
	void ToggleEntryMode(bool explicit_multi_line);

	void OnTransactionCreate(const tb::ui::TransactionStore::TransactionResult& result);
	void OnTransactionEdit(const tb::ui::TransactionStore::TransactionResult& result);

	[[nodiscard]] tb::dto::QueryTransactionCommand BuildCurrentListFilter() const;
	[[nodiscard]] double ComputeLinesSum() const noexcept;
	[[nodiscard]] std::string ResolveCurrencyTag(const std::string& currency_guid) const;

	tb::ui::BookStore& GetBookStore();
	tb::ui::TransactionStore& GetTransactionStore();
	tb::ui::AccountStore& GetAccountStore();
	tb::ui::PartnerStore& GetPartnerStore();
	tb::ui::ProductStore& GetProductStore();
	tb::ui::CurrencyStore& GetCurrencyStore();
	std::string Tr(std::string_view key, std::string_view fallback) const;

	// Checked on the UI thread to ignore late store callbacks after view destruction.
	std::shared_ptr<bool> m_alive{ std::make_shared<bool>(true) };

	// Active book tracking
	std::string m_loadedBookGuid;

	// List mode state & filters
	std::vector<tb::dto::Transaction> m_transactions;
	std::unordered_set<std::string> m_expandedGuids;
	std::array<char, 256> m_searchBuffer{};
	std::string m_activeSearchTerm;

	std::string m_filterCurrencyGuid;
	std::string m_filterAccountGuid;
	std::string m_filterAccountName;
	std::string m_filterPartnerGuid;
	std::string m_filterPartnerName;
	std::string m_filterProductGuid;
	std::string m_filterProductName;
	std::array<char, 16> m_filterPostedFromBuffer{};
	std::array<char, 16> m_filterPostedToBuffer{};
	std::string m_activePostedFrom;
	std::string m_activePostedTo;
	bool m_useMinAmountFilter{ false };
	bool m_useMaxAmountFilter{ false };
	double m_filterMinAmount{ 0.0 };
	double m_filterMaxAmount{ 0.0 };
	bool m_showAdvancedFilters{ false };

	std::uint32_t m_currentPage{ 0 };
	std::uint32_t m_pageSize{ 20 };
	std::uint64_t m_listLoadGeneration{ 0 };
	std::uint64_t m_lastKnownTotalCount{ 0 };
	bool m_hadTotalCount{ false };
	bool m_hasFetchedInitialPage{ false };
	bool m_isLoadingList{ false };

	// Delete confirmation modal state
	std::string m_pendingDeleteGuid;
	std::string m_pendingDeleteDescription;
	bool m_openDeletePopup{ false };
	bool m_closeDeletePopup{ false };
	bool m_isDeleting{ false };

	// View / Edit / Create state
	std::optional<tb::dto::Transaction> m_transaction;
	std::array<char, 16> m_postedDateBuffer{};
	std::array<char, 256> m_descriptionBuffer{};
	std::array<char, 2048> m_notesBuffer{};
	std::string m_selectedCurrencyGuid;

	bool m_explicitMultiLineMode{ false };
	std::string m_offsetAccountGuid;
	std::string m_offsetAccountName;
	std::vector<FormItemRow> m_formItems;

	// Lookup lists
	std::vector<tb::dto::Currency> m_currencies;
	bool m_lookupsLoaded{ false };

	// Shared picker target state
	PickerTarget m_pickerTarget{ PickerTarget::None };
	std::size_t m_pickerTargetLineIndex{ 0 };

	// Account picker popup state
	std::vector<tb::dto::Account> m_accountPickerItems;
	std::array<char, 256> m_accountPickerSearchBuffer{};
	std::string m_accountPickerActiveSearch;
	std::uint32_t m_accountPickerPage{ 0 };
	std::uint32_t m_accountPickerPageSize{ 15 };
	bool m_isLoadingAccountPicker{ false };
	bool m_openAccountPopup{ false };
	bool m_closeAccountPopup{ false };

	// Partner picker popup state
	std::vector<tb::dto::Partner> m_partnerPickerItems;
	std::array<char, 256> m_partnerPickerSearchBuffer{};
	std::string m_partnerPickerActiveSearch;
	std::uint32_t m_partnerPickerPage{ 0 };
	std::uint32_t m_partnerPickerPageSize{ 15 };
	bool m_isLoadingPartnerPicker{ false };
	bool m_openPartnerPopup{ false };
	bool m_closePartnerPopup{ false };

	// Product picker popup state
	std::vector<tb::dto::Product> m_productPickerItems;
	std::array<char, 256> m_productPickerSearchBuffer{};
	std::string m_productPickerActiveSearch;
	std::uint32_t m_productPickerPage{ 0 };
	std::uint32_t m_productPickerPageSize{ 15 };
	bool m_isLoadingProductPicker{ false };
	bool m_openProductPopup{ false };
	bool m_closeProductPopup{ false };

	bool m_openedFromView{ false };
	bool m_isLoadingTransaction{ false };
	bool m_transactionLoadRequested{ false };
	bool m_isSubmitting{ false };
	std::string m_errorMessage;
}; // cl TransactionsView

} // ns tb::ui

#endif