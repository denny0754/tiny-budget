#ifndef TB_UI_VIEWS_PARTNERS_VIEW_HPP
#define TB_UI_VIEWS_PARTNERS_VIEW_HPP

#include "ui/PartnerViewData.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/stores/PartnerStore.hpp"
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

class PartnersView : public tb::ui::GenericView
{
public:
	PartnersView(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> data
	);

	~PartnersView() override;

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	void RenderListMode();
	void RenderViewMode();
	void RenderEditMode();
	void RenderCreateMode();
	void RenderPartnerForm(bool is_edit_mode);

	void FetchPage(std::uint32_t page, bool force_refresh = false);
	void LoadPartnerForDetail(const std::string& guid);
	void PopulateFormFromPartner(const tb::dto::Partner& partner);
	void ResetFormForCreate();

	void OnPartnerCreate(const tb::ui::PartnerStore::PartnerResult& result);
	void OnPartnerEdit(const tb::ui::PartnerStore::PartnerResult& result);

	tb::ui::BookStore& GetBookStore();
	tb::ui::PartnerStore& GetPartnerStore();
	std::string Tr(std::string_view key, std::string_view fallback) const;

	// Checked on the UI thread to ignore late store callbacks after view destruction.
	std::shared_ptr<bool> m_alive{ std::make_shared<bool>(true) };

	// Active book tracking
	std::string m_loadedBookGuid;

	// List mode state
	std::vector<tb::dto::Partner> m_partners;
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
	std::optional<tb::dto::Partner> m_partner;
	std::array<char, 256> m_name1Buffer{};
	std::array<char, 256> m_name2Buffer{};
	std::array<char, 256> m_name3Buffer{};
	bool m_openedFromView{ false };
	bool m_isLoadingPartner{ false };
	bool m_partnerLoadRequested{ false };
	bool m_isSubmitting{ false };
	std::string m_errorMessage;
}; // cl PartnersView

} // ns tb::ui

#endif