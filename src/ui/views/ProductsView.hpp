#ifndef TB_UI_VIEWS_PRODUCTS_VIEW_HPP
#define TB_UI_VIEWS_PRODUCTS_VIEW_HPP

#include "ui/ProductViewData.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/stores/CurrencyStore.hpp"
#include "ui/stores/PartnerStore.hpp"
#include "ui/stores/ProductStore.hpp"
#include "ui/views/GenericView.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tb::ui
{

class ProductsView : public tb::ui::GenericView
{
public:
	ProductsView(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> data
	);

	~ProductsView() override;

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	void RenderListMode();
	void RenderProductTreeNode(std::size_t product_index, std::uint32_t depth);
	void RenderViewMode();
	void RenderEditMode();
	void RenderCreateMode();
	void RenderProductForm(bool is_edit_mode);
	void RenderPartnerPickerModal();
	void RenderProductPickerModal(
		const char* popup_id,
		const std::string& title,
		bool& close_flag,
		bool is_parent_picker
	);

	void FetchAllProducts(bool force_refresh = false);
	void FetchProductTreeBatch(std::uint32_t batch_page, std::uint64_t request_token, bool force_refresh);
	void RebuildTree();
	void FetchPickerPartners(std::uint32_t page);
	void FetchPickerProducts(std::uint32_t page);
	void LoadProductForDetail(const std::string& guid);
	void LoadFormLookups();
	void PopulateFormFromProduct(const tb::dto::Product& product);
	void ResetFormForCreate();

	void OnProductCreate(const tb::ui::ProductStore::ProductResult& result);
	void OnProductEdit(const tb::ui::ProductStore::ProductResult& result);

	[[nodiscard]] std::uint32_t GetRootTotalPages() const noexcept;
	[[nodiscard]] bool IsInvalidParentCandidate(const tb::dto::Product& candidate) const noexcept;

	tb::ui::BookStore& GetBookStore();
	tb::ui::ProductStore& GetProductStore();
	tb::ui::PartnerStore& GetPartnerStore();
	tb::ui::CurrencyStore& GetCurrencyStore();
	std::string Tr(std::string_view key, std::string_view fallback) const;

	// Checked on the UI thread to ignore late store callbacks after view destruction.
	std::shared_ptr<bool> m_alive{ std::make_shared<bool>(true) };

	// Active book tracking
	std::string m_loadedBookGuid;

	// List mode & client-side hierarchy state (pagination counts root nodes only)
	std::vector<tb::dto::Product> m_allProducts;
	std::vector<tb::dto::Product> m_pendingTreeProducts;
	std::unordered_map<std::string, std::size_t> m_productIndexByGuid;
	std::unordered_map<std::string, std::vector<std::size_t>> m_childrenByParentGuid;
	std::vector<std::size_t> m_rootProductIndices;
	std::unordered_set<std::string> m_expandedGuids;

	std::array<char, 256> m_searchBuffer{};
	std::string m_activeSearchTerm;
	bool m_filterRootOnly{ false };
	bool m_filterValidOnly{ false };
	std::uint32_t m_currentPage{ 0 };
	std::uint32_t m_pageSize{ 20 };
	std::uint64_t m_treeLoadGeneration{ 0 };
	std::uint64_t m_lastKnownTotalCount{ 0 };
	bool m_hadTotalCount{ false };
	bool m_hasFetchedInitialTree{ false };
	bool m_isLoadingList{ false };

	// Delete confirmation modal state
	std::string m_pendingDeleteGuid;
	std::string m_pendingDeleteName;
	bool m_openDeletePopup{ false };
	bool m_closeDeletePopup{ false };
	bool m_isDeleting{ false };

	// View / Edit / Create state
	std::optional<tb::dto::Product> m_product;
	std::array<char, 256> m_nameBuffer{};
	std::array<char, 2048> m_descriptionBuffer{};
	std::array<char, 16> m_validFromBuffer{};
	std::array<char, 16> m_validToBuffer{};
	double m_price{ 0.0 };

	std::string m_selectedCurrencyGuid;
	std::string m_selectedPartnerGuid;
	std::string m_selectedPartnerName;
	std::string m_selectedParentGuid;
	std::string m_selectedParentName;
	std::string m_selectedReplacedByGuid;
	std::string m_selectedReplacedByName;

	// Lookup lists for form combos
	std::vector<tb::dto::Currency> m_currencies;
	bool m_lookupsLoaded{ false };

	// Partner picker popup state
	std::vector<tb::dto::Partner> m_partnerPickerItems;
	std::array<char, 256> m_partnerPickerSearchBuffer{};
	std::string m_partnerPickerActiveSearch;
	std::uint32_t m_partnerPickerPage{ 0 };
	std::uint32_t m_partnerPickerPageSize{ 15 };
	bool m_isLoadingPartnerPicker{ false };
	bool m_openPartnerPopup{ false };
	bool m_closePartnerPopup{ false };

	// Parent / Replacement product picker popup state
	std::vector<tb::dto::Product> m_pickerProducts;
	std::array<char, 256> m_pickerSearchBuffer{};
	std::string m_pickerActiveSearch;
	std::uint32_t m_pickerPage{ 0 };
	std::uint32_t m_pickerPageSize{ 15 };
	bool m_isLoadingPicker{ false };
	bool m_openParentPopup{ false };
	bool m_closeParentPopup{ false };
	bool m_openReplacementPopup{ false };
	bool m_closeReplacementPopup{ false };

	bool m_openedFromView{ false };
	bool m_isLoadingProduct{ false };
	bool m_productLoadRequested{ false };
	bool m_isSubmitting{ false };
	std::string m_errorMessage;
}; // cl ProductsView

} // ns tb::ui

#endif