#ifndef TB_UI_VIEWS_ACCOUNTS_VIEW_HPP
#define TB_UI_VIEWS_ACCOUNTS_VIEW_HPP

#include "ui/AccountViewData.hpp"
#include "ui/stores/AccountStore.hpp"
#include "ui/stores/AccountTypeStore.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/views/GenericView.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tb::ui
{

class AccountsView : public tb::ui::GenericView
{
public:
	AccountsView(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> data
	);

	~AccountsView() override;

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	void RenderListMode();
	void RenderViewMode();
	void RenderEditMode();
	void RenderCreateMode();
	void RenderAccountForm(bool is_edit_mode);

	void FetchPage(std::uint32_t page, bool force_refresh = false);
	void LoadAccountForDetail(const std::string& guid);
	void LoadFormLookups();
	void PopulateFormFromAccount(const tb::dto::Account& account);
	void ResetFormForCreate();

	void OnAccountCreate(const tb::ui::AccountStore::AccountResult& result);
	void OnAccountEdit(const tb::ui::AccountStore::AccountResult& result);

	tb::ui::BookStore& GetBookStore();
	tb::ui::AccountStore& GetAccountStore();
	tb::ui::AccountTypeStore& GetAccountTypeStore();
	std::string Tr(std::string_view key, std::string_view fallback) const;

	// Checked on the UI thread to ignore late store callbacks after view destruction.
	std::shared_ptr<bool> m_alive{ std::make_shared<bool>(true) };

	// Active book tracking
	std::string m_loadedBookGuid;

	// List mode state
	std::vector<tb::dto::Account> m_accounts;
	std::array<char, 256> m_searchBuffer{};
	std::string m_activeSearchTerm;
	std::uint32_t m_currentPage{ 0 };
	std::uint32_t m_pageSize{ 20 };
	std::uint64_t m_lastKnownTotalCount{ 0 };
	bool m_hadTotalCount{ false };
	bool m_hasFetchedInitialPage{ false };
	bool m_isLoadingList{ false };

	// Delete confirmation modal state
	std::string m_pendingDeleteGuid;
	std::string m_pendingDeleteName;
	bool m_openDeletePopup{ false };
	bool m_closeDeletePopup{ false };
	bool m_isDeleting{ false };

	// View / Edit / Create state
	std::optional<tb::dto::Account> m_account;
	std::array<char, 256> m_name1Buffer{};
	std::array<char, 256> m_name2Buffer{};
	std::array<char, 256> m_name3Buffer{};
	std::string m_selectedAccountTypeGuid;

	// Lookup list for Account Type combo
	std::vector<tb::dto::AccountType> m_accountTypes;
	bool m_lookupsLoaded{ false };

	bool m_openedFromView{ false };
	bool m_isLoadingAccount{ false };
	bool m_accountLoadRequested{ false };
	bool m_isSubmitting{ false };
	std::string m_errorMessage;
}; // cl AccountsView

} // ns tb::ui

#endif