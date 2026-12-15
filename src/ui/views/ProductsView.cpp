#include "events/PushView.hpp"
#include "ui/views/ProductsView.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <format>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <utility>

#include <imgui.h>

namespace
{

constexpr std::uint32_t kTreeFetchBatchSize = 500;
constexpr std::uint32_t kMaxTreeRenderDepth = 64;

template<std::size_t N>
void CopyToBuffer(std::string_view source, std::array<char, N>& dest)
{
	static_assert(N > 0, "Destination buffer must have non-zero size.");
	const std::size_t copyLen = std::min(source.size(), N - 1);
	if (copyLen > 0)
	{
		std::memcpy(dest.data(), source.data(), copyLen);
	}
	dest[copyLen] = '\0';
}

std::string TrimWhitespace(std::string_view text)
{
	const auto first = text.find_first_not_of(" \t\n\r\f\v");
	if (first == std::string_view::npos)
	{
		return {};
	}
	const auto last = text.find_last_not_of(" \t\n\r\f\v");
	return std::string(text.substr(first, last - first + 1));
}

std::string FormatTimestamp(std::chrono::system_clock::time_point tp)
{
	if (tp == std::chrono::system_clock::time_point{})
	{
		return "-";
	}

	const std::time_t rawTime = std::chrono::system_clock::to_time_t(tp);
	std::tm localTm{};
#if defined(_WIN32)
	localtime_s(&localTm, &rawTime);
#else
	localtime_r(&rawTime, &localTm);
#endif

	std::ostringstream oss;
	oss << std::put_time(&localTm, "%Y-%m-%d %H:%M");
	return oss.str();
}

std::string FormatDate(std::chrono::system_clock::time_point tp)
{
	if (tp == std::chrono::system_clock::time_point{})
	{
		return {};
	}

	const std::time_t rawTime = std::chrono::system_clock::to_time_t(tp);
	std::tm localTm{};
#if defined(_WIN32)
	localtime_s(&localTm, &rawTime);
#else
	localtime_r(&rawTime, &localTm);
#endif

	std::ostringstream oss;
	oss << std::put_time(&localTm, "%Y-%m-%d");
	return oss.str();
}

std::string TodayDateString()
{
	return FormatDate(std::chrono::system_clock::now());
}

std::optional<std::chrono::system_clock::time_point> ParseDate(std::string_view text, bool end_of_day)
{
	const std::string trimmed = TrimWhitespace(text);
	if (trimmed.size() != 10 || trimmed[4] != '-' || trimmed[7] != '-')
	{
		return std::nullopt;
	}

	int year = 0;
	int month = 0;
	int day = 0;
	if (std::sscanf(trimmed.c_str(), "%4d-%2d-%2d", &year, &month, &day) != 3)
	{
		return std::nullopt;
	}

	if (year < 1900 || year > 9999 || month < 1 || month > 12 || day < 1)
	{
		return std::nullopt;
	}

	const bool isLeap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
	constexpr std::array<int, 12> kDaysInMonth{ 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	const int maxDay = (month == 2 && isLeap) ? 29 : kDaysInMonth[static_cast<std::size_t>(month - 1)];
	if (day > maxDay)
	{
		return std::nullopt;
	}

	std::tm tmValue{};
	tmValue.tm_year = year - 1900;
	tmValue.tm_mon = month - 1;
	tmValue.tm_mday = day;
	tmValue.tm_hour = end_of_day ? 23 : 0;
	tmValue.tm_min = end_of_day ? 59 : 0;
	tmValue.tm_sec = end_of_day ? 59 : 0;
	tmValue.tm_isdst = -1;

	const std::time_t rawTime = std::mktime(&tmValue);
	if (rawTime == static_cast<std::time_t>(-1))
	{
		return std::nullopt;
	}

	return std::chrono::system_clock::from_time_t(rawTime);
}

std::string FormatPartnerDisplayName(const tb::dto::Partner& partner)
{
	std::string full = partner.name1;
	if (!partner.name2.empty())
	{
		if (!full.empty()) full += ' ';
		full += partner.name2;
	}
	if (!partner.name3.empty())
	{
		if (!full.empty()) full += ' ';
		full += partner.name3;
	}
	return full;
}

std::string FormatCurrencyDisplay(const tb::dto::Currency& currency)
{
	if (!currency.label.empty())
	{
		return std::format("{} ({}) - {}", currency.code, currency.symbol, currency.label);
	}
	return std::format("{} ({})", currency.code, currency.symbol);
}

} // ns

namespace tb::ui
{

ProductsView::ProductsView(
	std::unique_ptr<tb::ui::ViewContext> context,
	std::unique_ptr<tb::ui::ViewData> data
)
	: GenericView(std::move(context), std::move(data))
{
}

ProductsView::~ProductsView()
{
	*m_alive = false;
}

void ProductsView::Update()
{
	auto* productData = GetData<tb::ui::ProductViewData>();
	if (!productData)
	{
		return;
	}

	const auto& activeBook = GetBookStore().GetActiveBook();
	const std::string currentBookGuid = activeBook.has_value() ? activeBook->guid : std::string{};

	if (productData->view_mode == tb::ui::ProductViewMode::List)
	{
		if (!activeBook.has_value())
		{
			m_loadedBookGuid.clear();
			m_allProducts.clear();
			m_pendingTreeProducts.clear();
			m_productIndexByGuid.clear();
			m_childrenByParentGuid.clear();
			m_rootProductIndices.clear();
			m_expandedGuids.clear();
			m_hasFetchedInitialTree = false;
			return;
		}

		if (currentBookGuid != m_loadedBookGuid)
		{
			m_loadedBookGuid = currentBookGuid;
			m_currentPage = 0;
			m_expandedGuids.clear();
			m_hasFetchedInitialTree = false;
		}

		if (!m_hasFetchedInitialTree && !m_isLoadingList)
		{
			FetchAllProducts();
			return;
		}

		// Reload the client-side tree when another ProductsView mutates or invalidates ProductStore's cache.
		auto& store = GetProductStore();
		const bool hasTotalCount = store.HasTotalCount();
		const std::uint64_t totalCount = store.GetTotalCount();
		if (!m_isLoadingList && (hasTotalCount != m_hadTotalCount || (hasTotalCount && totalCount != m_lastKnownTotalCount)))
		{
			FetchAllProducts();
		}
	}
	else if (productData->view_mode == tb::ui::ProductViewMode::Create)
	{
		if (currentBookGuid != m_loadedBookGuid)
		{
			m_loadedBookGuid = currentBookGuid;
			m_lookupsLoaded = false;
			ResetFormForCreate();
		}

		if (activeBook.has_value() && !m_lookupsLoaded)
		{
			LoadFormLookups();
		}
	}
	else if (productData->view_mode == tb::ui::ProductViewMode::View || productData->view_mode == tb::ui::ProductViewMode::Edit)
	{
		if (!m_productLoadRequested && !m_product.has_value())
		{
			m_loadedBookGuid = currentBookGuid;
			if (productData->product_guid.has_value() && !productData->product_guid->empty())
			{
				LoadProductForDetail(*productData->product_guid);
			}
			else
			{
				m_productLoadRequested = true;
				m_errorMessage = Tr("products.error.missing_id", "Missing product identifier.");
			}
		}

		if (productData->view_mode == tb::ui::ProductViewMode::Edit && activeBook.has_value() && !m_lookupsLoaded)
		{
			LoadFormLookups();
		}
	}
}

tb::ui::LayerType ProductsView::GetLayerType()
{
	return tb::ui::LayerType::User;
}

void ProductsView::Render()
{
	auto* productData = GetData<tb::ui::ProductViewData>();
	if (!productData)
	{
		TB_LOG_CORE_CRT("Product data is null. Render is cancelled.");
		Close();
		return;
	}

	std::string visibleTitle;
	ImVec2 initialSize(620.0f, 520.0f);
	ImVec2 minSize(460.0f, 320.0f);

	switch (productData->view_mode)
	{
	case tb::ui::ProductViewMode::List:
	visibleTitle = Tr("products.window.list", "Products");
	initialSize = ImVec2(1140.0f, 560.0f);
	minSize = ImVec2(840.0f, 360.0f);
	break;
	case tb::ui::ProductViewMode::View:
	visibleTitle = m_product.has_value()
		? std::format("{} - {}", Tr("products.window.view", "Product Details"), m_product->name)
		: Tr("products.window.view", "Product Details");
	initialSize = ImVec2(600.0f, 480.0f);
	break;
	case tb::ui::ProductViewMode::Edit:
	visibleTitle = m_product.has_value()
		? std::format("{} - {}", Tr("products.window.edit", "Edit Product"), m_product->name)
		: Tr("products.window.edit", "Edit Product");
	initialSize = ImVec2(640.0f, 540.0f);
	break;
	case tb::ui::ProductViewMode::Create:
	visibleTitle = Tr("products.window.create", "Create Product");
	initialSize = ImVec2(640.0f, 520.0f);
	break;
	}

	// Suffix with the instance view GUID so multiple open windows never collide
	// and in-place View <-> Edit switches preserve window geometry and state.
	const std::string windowTitle = std::format("{}###ProductsView_{}", visibleTitle, GetViewGuid());

	ImGui::SetNextWindowSize(initialSize, ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(minSize, ImVec2(FLT_MAX, FLT_MAX));

	bool open = !ShouldClose();
	if (ImGui::Begin(windowTitle.c_str(), &open))
	{
		switch (productData->view_mode)
		{
		case tb::ui::ProductViewMode::Create:
		RenderCreateMode();
		break;
		case tb::ui::ProductViewMode::Edit:
		RenderEditMode();
		break;
		case tb::ui::ProductViewMode::View:
		RenderViewMode();
		break;
		case tb::ui::ProductViewMode::List:
		RenderListMode();
		break;
		}
	}
	ImGui::End();

	if (!open)
	{
		Close();
	}
}

void ProductsView::RenderListMode()
{
	auto& store = GetProductStore();
	const auto& theme = GetContext()->themeManager;

	if (!GetBookStore().HasActiveBook())
	{
		auto style = theme.GetStyle("text.muted");
		ImGui::TextWrapped(
			"%s",
			Tr("products.warning.no_active_book", "Please open a book first to manage its products.").c_str()
		);
		return;
	}

	if (auto style = theme.GetStyle("buttons.primary");
		ImGui::Button(std::format("{}##create_product", Tr("products.action.create", "Create")).c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			ProductsView,
			std::make_unique<tb::ui::ProductViewData>(tb::ui::ProductViewMode::Create)
		);
	}

	ImGui::SameLine();
	ImGui::SetNextItemWidth(220.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##product_search",
		Tr("products.search.placeholder", "Search products...").c_str(),
		m_searchBuffer.data(),
		m_searchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##search_products", Tr("common.search", "Search")).c_str()) || submitSearch)
	{
		m_activeSearchTerm = TrimWhitespace(m_searchBuffer.data());
		m_currentPage = 0;
		FetchAllProducts();
	}

	if (!m_activeSearchTerm.empty() || m_searchBuffer[0] != '\0')
	{
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("{}##clear_search", Tr("common.clear", "Clear")).c_str()))
		{
			m_searchBuffer[0] = '\0';
			m_activeSearchTerm.clear();
			m_currentPage = 0;
			FetchAllProducts();
		}
	}

	ImGui::SameLine();
	if (ImGui::Checkbox(Tr("products.filter.root_only", "Root only").c_str(), &m_filterRootOnly))
	{
		m_currentPage = 0;
		FetchAllProducts();
	}

	ImGui::SameLine();
	if (ImGui::Checkbox(Tr("products.filter.valid_only", "Currently valid").c_str(), &m_filterValidOnly))
	{
		m_currentPage = 0;
		FetchAllProducts();
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(m_isLoadingList);
	if (ImGui::Button(std::format("{}##refresh_products", Tr("common.refresh", "Refresh")).c_str()))
	{
		FetchAllProducts(true);
	}
	ImGui::EndDisabled();

	if (!m_errorMessage.empty())
	{
		auto style = theme.GetStyle("colors.danger");
		ImGui::TextWrapped("%s", m_errorMessage.c_str());
	}

	ImGui::Separator();

	const ImGuiTableFlags tableFlags =
		ImGuiTableFlags_Borders |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_Resizable |
		ImGuiTableFlags_ScrollY;

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
	if (ImGui::BeginTable("ProductsTable", 6, tableFlags, ImVec2(0.0f, -footerHeight)))
	{
		ImGui::TableSetupColumn(Tr("products.field.name", "Name").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.25f);
		ImGui::TableSetupColumn(Tr("products.field.parent", "Parent Product").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.20f);
		ImGui::TableSetupColumn(Tr("products.field.partner", "Partner").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.19f);
		ImGui::TableSetupColumn(Tr("products.field.price", "Price").c_str(), ImGuiTableColumnFlags_WidthFixed, 115.0f);
		ImGui::TableSetupColumn(Tr("products.field.validity", "Validity").c_str(), ImGuiTableColumnFlags_WidthFixed, 190.0f);
		ImGui::TableSetupColumn(Tr("common.actions", "Actions").c_str(), ImGuiTableColumnFlags_WidthFixed, 180.0f);
		ImGui::TableHeadersRow();

		// Paginate only root/top-level products; expanded child/leaf rows do not count toward m_pageSize.
		const std::size_t startRootIdx = static_cast<std::size_t>(m_currentPage) * m_pageSize;
		const std::size_t endRootIdx = std::min(startRootIdx + m_pageSize, m_rootProductIndices.size());

		for (std::size_t i = startRootIdx; i < endRootIdx; ++i)
		{
			RenderProductTreeNode(m_rootProductIndices[i], 0);
		}

		ImGui::EndTable();
	}

	if (m_openDeletePopup)
	{
		ImGui::OpenPopup("##ConfirmDeleteProductModal");
		m_openDeletePopup = false;
	}

	if (ImGui::BeginPopupModal("##ConfirmDeleteProductModal", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		if (m_closeDeletePopup)
		{
			m_closeDeletePopup = false;
			m_pendingDeleteGuid.clear();
			m_pendingDeleteName.clear();
			ImGui::CloseCurrentPopup();
		}

		ImGui::Text(
			"%s",
			std::format(
				"{} \"{}\"?",
				Tr("products.delete.confirm_prompt", "Are you sure you want to delete"),
				m_pendingDeleteName
			).c_str()
		);
		ImGui::Spacing();

		ImGui::BeginDisabled(m_isDeleting);
		if (auto style = theme.GetStyle(m_isDeleting ? "buttons.danger.disabled" : "buttons.danger");
			ImGui::Button(std::format("{}##confirm_delete", Tr("common.delete", "Delete")).c_str()))
		{
			m_isDeleting = true;
			const std::string targetGuid = m_pendingDeleteGuid;
			store.DeleteProduct(
				targetGuid,
				[this, alive = m_alive](const tb::ui::ProductStore::DeleteProductResult& result) {
					if (!*alive)
					{
						return;
					}

					m_isDeleting = false;
					m_closeDeletePopup = true;
					if (result.error)
					{
						m_errorMessage = result.error_message;
					}
					else
					{
						m_errorMessage.clear();
						FetchAllProducts(true);
					}
				}
			);
		}

		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("{}##cancel_delete", Tr("common.cancel", "Cancel")).c_str()))
		{
			m_pendingDeleteGuid.clear();
			m_pendingDeleteName.clear();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();

		ImGui::EndPopup();
	}

	// Pagination footer (counts root products; descendants expand inline without consuming page slots)
	ImGui::Separator();
	const std::uint32_t totalPages = std::max<std::uint32_t>(1, GetRootTotalPages());
	const bool canGoPrev = !m_isLoadingList && m_currentPage > 0;
	const bool canGoNext = !m_isLoadingList && ((m_currentPage + 1) < totalPages);

	ImGui::BeginDisabled(!canGoPrev);
	if (ImGui::Button(std::format("{}##prev_page", Tr("common.previous", "Previous")).c_str()))
	{
		--m_currentPage;
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	{
		auto style = theme.GetStyle("text.muted");
		ImGui::Text(
			"%s",
			std::format(
				"{} {} / {} ({} {})",
				Tr("common.page", "Page"),
				m_currentPage + 1,
				totalPages,
				m_rootProductIndices.size(),
				Tr("products.total_suffix", "total")
			).c_str()
		);
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(!canGoNext);
	if (ImGui::Button(std::format("{}##next_page", Tr("common.next", "Next")).c_str()))
	{
		++m_currentPage;
	}
	ImGui::EndDisabled();

	if (m_isLoadingList)
	{
		ImGui::SameLine();
		auto style = theme.GetStyle("text.muted");
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
	}
}

void ProductsView::RenderProductTreeNode(std::size_t product_index, std::uint32_t depth)
{
	if (depth > kMaxTreeRenderDepth || product_index >= m_allProducts.size())
	{
		return;
	}

	const auto& theme = GetContext()->themeManager;
	const auto& product = m_allProducts[product_index];

	const auto childrenIt = m_childrenByParentGuid.find(product.guid);
	const bool hasChildren = (childrenIt != m_childrenByParentGuid.end() && !childrenIt->second.empty());
	bool isExpanded = hasChildren && m_expandedGuids.contains(product.guid);

	ImGui::TableNextRow();
	ImGui::PushID(product.guid.c_str());

	// Column 0: Product Name with hierarchy indentation and click-to-expand disclosure node
	ImGui::TableSetColumnIndex(0);
	const float indentWidth = static_cast<float>(depth) * 16.0f;
	if (indentWidth > 0.0f)
	{
		ImGui::Indent(indentWidth);
	}

	if (hasChildren)
	{
		ImGui::SetNextItemOpen(isExpanded, ImGuiCond_Always);
		ImGui::TreeNodeEx(
			"##tree_node",
			ImGuiTreeNodeFlags_NoTreePushOnOpen,
			"%s",
			product.name.c_str()
		);
		if (ImGui::IsItemToggledOpen())
		{
			isExpanded = !isExpanded;
			if (isExpanded)
			{
				m_expandedGuids.insert(product.guid);
			}
			else
			{
				m_expandedGuids.erase(product.guid);
			}
		}
	}
	else
	{
		ImGui::TreeNodeEx(
			"##tree_leaf",
			ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen,
			"%s",
			product.name.c_str()
		);
	}

	if (indentWidth > 0.0f)
	{
		ImGui::Unindent(indentWidth);
	}

	// Column 1: Parent Product
	ImGui::TableSetColumnIndex(1);
	{
		std::string parentDisplay = "-";
		if (!product.parent_name.empty())
		{
			parentDisplay = product.parent_name;
		}
		else if (!product.parent_guid.empty())
		{
			if (const auto parentIt = m_productIndexByGuid.find(product.parent_guid);
				parentIt != m_productIndexByGuid.end())
			{
				parentDisplay = m_allProducts[parentIt->second].name;
			}
		}

		auto style = theme.GetStyle("text.muted");
		ImGui::TextUnformatted(parentDisplay.c_str());
	}

	// Column 2: Partner
	ImGui::TableSetColumnIndex(2);
	{
		auto style = theme.GetStyle("text.muted");
		ImGui::TextUnformatted(product.partner_name.empty() ? "-" : product.partner_name.c_str());
	}

	// Column 3: Price
	ImGui::TableSetColumnIndex(3);
	const std::string currencyTag = !product.currency_symbol.empty() ? product.currency_symbol : product.currency_code;
	const std::string priceText = std::format("{:.2f} {}", product.price, currencyTag);
	ImGui::TextUnformatted(priceText.c_str());

	// Column 4: Validity
	ImGui::TableSetColumnIndex(4);
	{
		auto style = theme.GetStyle("text.muted");
		const std::string validityText = std::format("{} -> {}", FormatDate(product.valid_from), FormatDate(product.valid_to));
		ImGui::TextUnformatted(validityText.c_str());
	}

	// Column 5: Actions
	ImGui::TableSetColumnIndex(5);
	if (ImGui::SmallButton(Tr("common.view", "View").c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			ProductsView,
			std::make_unique<tb::ui::ProductViewData>(tb::ui::ProductViewMode::View, product.guid)
		);
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::SmallButton(Tr("common.edit", "Edit").c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			ProductsView,
			std::make_unique<tb::ui::ProductViewData>(tb::ui::ProductViewMode::Edit, product.guid)
		);
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.danger");
		ImGui::SmallButton(Tr("common.delete", "Delete").c_str()))
	{
		m_pendingDeleteGuid = product.guid;
		m_pendingDeleteName = product.name;
		m_openDeletePopup = true;
		m_closeDeletePopup = false;
	}

	ImGui::PopID();

	if (hasChildren && isExpanded)
	{
		for (const std::size_t childIndex : childrenIt->second)
		{
			RenderProductTreeNode(childIndex, depth + 1);
		}
	}
}

void ProductsView::RenderViewMode()
{
	const auto& theme = GetContext()->themeManager;

	if (m_isLoadingProduct)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	if (!m_product.has_value())
	{
		if (ImGui::BeginChild("##ViewErrorRegion", ImVec2(0.0f, -footerHeight)))
		{
			if (!m_errorMessage.empty())
			{
				auto style = theme.GetStyle("colors.danger");
				ImGui::TextWrapped("%s", m_errorMessage.c_str());
			}
		}
		ImGui::EndChild();

		ImGui::Separator();
		ImGui::Spacing();
		if (ImGui::Button(std::format("{}##close_view", Tr("common.close", "Close")).c_str(), buttonSize))
		{
			Close();
		}
		return;
	}

	const auto& product = *m_product;

	if (ImGui::BeginChild("##ViewDetailsRegion", ImVec2(0.0f, -footerHeight)))
	{
		const ImGuiTableFlags detailTableFlags =
			ImGuiTableFlags_BordersInnerH |
			ImGuiTableFlags_PadOuterX |
			ImGuiTableFlags_SizingFixedFit;

		if (ImGui::BeginTable("##ProductViewTable", 2, detailTableFlags))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 140.0f);
			ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

			auto renderRow = [](const std::string& label, const std::string& value) {
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::TextUnformatted(label.c_str());
				ImGui::TableSetColumnIndex(1);
				ImGui::TextWrapped("%s", value.empty() ? "-" : value.c_str());
				};

			renderRow(Tr("products.field.name", "Name"), product.name);
			renderRow(Tr("products.field.book", "Book"), product.book_name);
			renderRow(Tr("products.field.partner", "Partner"), product.partner_name);
			renderRow(
				Tr("products.field.parent", "Parent Product"),
				product.parent_name.empty() ? Tr("products.parent.root", "None (Root)") : product.parent_name
			);
			renderRow(Tr("products.field.depth", "Hierarchy Depth"), std::to_string(product.depth_level));
			renderRow(
				Tr("products.field.is_leaf", "Leaf Product"),
				product.is_leaf ? Tr("common.yes", "Yes") : Tr("common.no", "No")
			);
			renderRow(Tr("products.field.replaced_by", "Replaced By"), product.replaced_by_name);

			const std::string currencyTag = !product.currency_symbol.empty() ? product.currency_symbol : product.currency_code;
			renderRow(Tr("products.field.price", "Price"), std::format("{:.2f} {}", product.price, currencyTag));
			renderRow(Tr("products.field.valid_from", "Valid From"), FormatDate(product.valid_from));
			renderRow(Tr("products.field.valid_to", "Valid To"), FormatDate(product.valid_to));
			renderRow(Tr("products.field.created_on", "Created On"), FormatTimestamp(product.created_on));
			renderRow(Tr("products.field.updated_on", "Updated On"), FormatTimestamp(product.updated_on));
			renderRow(Tr("products.field.description", "Description"), product.description);

			ImGui::EndTable();
		}
	}
	ImGui::EndChild();

	ImGui::Separator();
	ImGui::Spacing();

	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##switch_to_edit", Tr("common.edit", "Edit")).c_str(), buttonSize))
	{
		if (auto* productData = GetData<tb::ui::ProductViewData>())
		{
			m_errorMessage.clear();
			PopulateFormFromProduct(product);
			m_openedFromView = true;
			productData->view_mode = tb::ui::ProductViewMode::Edit;
		}
	}

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##close_view", Tr("common.close", "Close")).c_str(), buttonSize))
	{
		Close();
	}
}

void ProductsView::RenderEditMode()
{
	const auto& theme = GetContext()->themeManager;

	if (m_isLoadingProduct)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	if (!m_product.has_value())
	{
		const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
		if (ImGui::BeginChild("##EditErrorRegion", ImVec2(0.0f, -footerHeight)))
		{
			if (!m_errorMessage.empty())
			{
				auto style = theme.GetStyle("colors.danger");
				ImGui::TextWrapped("%s", m_errorMessage.c_str());
			}
		}
		ImGui::EndChild();

		ImGui::Separator();
		ImGui::Spacing();
		if (ImGui::Button(std::format("{}##close_edit", Tr("common.close", "Close")).c_str(), ImVec2(100.0f, 0.0f)))
		{
			Close();
		}
		return;
	}

	RenderProductForm(true);
}

void ProductsView::RenderCreateMode()
{
	const auto& theme = GetContext()->themeManager;

	if (!GetBookStore().HasActiveBook())
	{
		const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
		if (ImGui::BeginChild("##CreateNoBookRegion", ImVec2(0.0f, -footerHeight)))
		{
			auto style = theme.GetStyle("colors.danger");
			ImGui::TextWrapped(
				"%s",
				Tr("products.warning.no_active_book", "Please open a book first to manage its products.").c_str()
			);
		}
		ImGui::EndChild();

		ImGui::Separator();
		ImGui::Spacing();
		if (ImGui::Button(std::format("{}##close_create", Tr("common.close", "Close")).c_str(), ImVec2(100.0f, 0.0f)))
		{
			Close();
		}
		return;
	}

	RenderProductForm(false);
}

void ProductsView::RenderProductForm(bool is_edit_mode)
{
	const auto& theme = GetContext()->themeManager;
	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	ImGui::BeginDisabled(m_isSubmitting);

	if (ImGui::BeginChild("##ProductFormRegion", ImVec2(0.0f, -footerHeight)))
	{
		if (ImGui::BeginTable("##ProductFormTable", 2, ImGuiTableFlags_PadOuterX | ImGuiTableFlags_SizingFixedFit))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 140.0f);
			ImGui::TableSetupColumn("Input", ImGuiTableColumnFlags_WidthStretch);

			// Name
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("products.field.name", "Name").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##product_name", m_nameBuffer.data(), m_nameBuffer.size());

			// Parent Product (selected via popup; populates Partner on selection)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("products.field.parent", "Parent Product").c_str());
			ImGui::TableSetColumnIndex(1);
			{
				const std::string parentPreview = m_selectedParentGuid.empty()
					? Tr("products.parent.root", "None (Root)")
					: m_selectedParentName;
				const float clearBtnWidth = m_selectedParentGuid.empty() ? 0.0f : 70.0f;
				const float selectBtnWidth = 90.0f;
				const float spacing = ImGui::GetStyle().ItemSpacing.x;
				const float textWidth = std::max(
					80.0f,
					ImGui::GetContentRegionAvail().x - selectBtnWidth - (clearBtnWidth > 0.0f ? (clearBtnWidth + spacing) : 0.0f) - spacing
				);

				ImGui::SetNextItemWidth(textWidth);
				std::string readOnlyParent = parentPreview;
				ImGui::InputText("##parent_preview", readOnlyParent.data(), readOnlyParent.size() + 1, ImGuiInputTextFlags_ReadOnly);

				ImGui::SameLine();
				if (auto style = theme.GetStyle("buttons.secondary");
					ImGui::Button(std::format("{}##select_parent", Tr("common.select", "Select...")).c_str(), ImVec2(selectBtnWidth, 0.0f)))
				{
					m_pickerSearchBuffer[0] = '\0';
					m_pickerActiveSearch.clear();
					m_pickerPage = 0;
					m_openParentPopup = true;
					m_closeParentPopup = false;
					FetchPickerProducts(0);
				}

				if (!m_selectedParentGuid.empty())
				{
					ImGui::SameLine();
					if (auto style = theme.GetStyle("buttons.secondary");
						ImGui::Button(std::format("{}##clear_parent", Tr("common.clear", "Clear")).c_str(), ImVec2(clearBtnWidth, 0.0f)))
					{
						m_selectedParentGuid.clear();
						m_selectedParentName.clear();
					}
				}
			}

			// Partner (required; selected via popup or auto-populated when a parent is selected)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("products.field.partner", "Partner").c_str());
			ImGui::TableSetColumnIndex(1);
			{
				const std::string partnerPreview = m_selectedPartnerGuid.empty()
					? Tr("products.placeholder.select_partner", "Select partner...")
					: m_selectedPartnerName;
				const float clearBtnWidth = m_selectedPartnerGuid.empty() ? 0.0f : 70.0f;
				const float selectBtnWidth = 90.0f;
				const float spacing = ImGui::GetStyle().ItemSpacing.x;
				const float textWidth = std::max(
					80.0f,
					ImGui::GetContentRegionAvail().x - selectBtnWidth - (clearBtnWidth > 0.0f ? (clearBtnWidth + spacing) : 0.0f) - spacing
				);

				ImGui::SetNextItemWidth(textWidth);
				std::string readOnlyPartner = partnerPreview;
				ImGui::InputText("##partner_preview", readOnlyPartner.data(), readOnlyPartner.size() + 1, ImGuiInputTextFlags_ReadOnly);

				ImGui::SameLine();
				if (auto style = theme.GetStyle("buttons.secondary");
					ImGui::Button(std::format("{}##select_partner", Tr("common.select", "Select...")).c_str(), ImVec2(selectBtnWidth, 0.0f)))
				{
					m_partnerPickerSearchBuffer[0] = '\0';
					m_partnerPickerActiveSearch.clear();
					m_partnerPickerPage = 0;
					m_openPartnerPopup = true;
					m_closePartnerPopup = false;
					FetchPickerPartners(0);
				}

				if (!m_selectedPartnerGuid.empty())
				{
					ImGui::SameLine();
					if (auto style = theme.GetStyle("buttons.secondary");
						ImGui::Button(std::format("{}##clear_partner", Tr("common.clear", "Clear")).c_str(), ImVec2(clearBtnWidth, 0.0f)))
					{
						m_selectedPartnerGuid.clear();
						m_selectedPartnerName.clear();
					}
				}
			}

			// Currency (required)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("products.field.currency", "Currency").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			{
				std::string currencyPreview = Tr("products.placeholder.select_currency", "Select currency...");
				for (const auto& currency : m_currencies)
				{
					if (currency.guid == m_selectedCurrencyGuid)
					{
						currencyPreview = FormatCurrencyDisplay(currency);
						break;
					}
				}

				if (ImGui::BeginCombo("##product_currency", currencyPreview.c_str()))
				{
					for (const auto& currency : m_currencies)
					{
						const bool isSelected = (currency.guid == m_selectedCurrencyGuid);
						const std::string itemLabel = std::format("{}##{}", FormatCurrencyDisplay(currency), currency.guid);
						if (ImGui::Selectable(itemLabel.c_str(), isSelected))
						{
							m_selectedCurrencyGuid = currency.guid;
						}
						if (isSelected)
						{
							ImGui::SetItemDefaultFocus();
						}
					}
					ImGui::EndCombo();
				}
			}

			// Price
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("products.field.price", "Price").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputDouble("##product_price", &m_price, 0.0, 0.0, "%.2f");

			// Valid From (required YYYY-MM-DD)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("products.field.valid_from", "Valid From").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputTextWithHint("##product_valid_from", "YYYY-MM-DD", m_validFromBuffer.data(), m_validFromBuffer.size());

			// Valid To (required YYYY-MM-DD)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("products.field.valid_to", "Valid To").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputTextWithHint("##product_valid_to", "YYYY-MM-DD", m_validToBuffer.data(), m_validToBuffer.size());

			// Replaced By (Edit mode only)
			if (is_edit_mode)
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted(Tr("products.field.replaced_by", "Replaced By").c_str());
				ImGui::TableSetColumnIndex(1);
				{
					const std::string replacedPreview = m_selectedReplacedByGuid.empty()
						? Tr("common.none", "None")
						: m_selectedReplacedByName;
					const float clearBtnWidth = m_selectedReplacedByGuid.empty() ? 0.0f : 70.0f;
					const float selectBtnWidth = 90.0f;
					const float spacing = ImGui::GetStyle().ItemSpacing.x;
					const float textWidth = std::max(
						80.0f,
						ImGui::GetContentRegionAvail().x - selectBtnWidth - (clearBtnWidth > 0.0f ? (clearBtnWidth + spacing) : 0.0f) - spacing
					);

					ImGui::SetNextItemWidth(textWidth);
					std::string readOnlyReplaced = replacedPreview;
					ImGui::InputText("##replaced_by_preview", readOnlyReplaced.data(), readOnlyReplaced.size() + 1, ImGuiInputTextFlags_ReadOnly);

					ImGui::SameLine();
					if (auto style = theme.GetStyle("buttons.secondary");
						ImGui::Button(std::format("{}##select_replaced_by", Tr("common.select", "Select...")).c_str(), ImVec2(selectBtnWidth, 0.0f)))
					{
						m_pickerSearchBuffer[0] = '\0';
						m_pickerActiveSearch.clear();
						m_pickerPage = 0;
						m_openReplacementPopup = true;
						m_closeReplacementPopup = false;
						FetchPickerProducts(0);
					}

					if (!m_selectedReplacedByGuid.empty())
					{
						ImGui::SameLine();
						if (auto style = theme.GetStyle("buttons.secondary");
							ImGui::Button(std::format("{}##clear_replaced_by", Tr("common.clear", "Clear")).c_str(), ImVec2(clearBtnWidth, 0.0f)))
						{
							m_selectedReplacedByGuid.clear();
							m_selectedReplacedByName.clear();
						}
					}
				}
			}

			// Description
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("products.field.description", "Description").c_str());
			ImGui::TableSetColumnIndex(1);
			const float errorReserve = m_errorMessage.empty()
				? 0.0f
				: (ImGui::GetTextLineHeightWithSpacing() * 2.0f + ImGui::GetStyle().ItemSpacing.y);
			const float descriptionHeight = std::max(110.0f, ImGui::GetContentRegionAvail().y - errorReserve);
			ImGui::InputTextMultiline(
				"##product_description",
				m_descriptionBuffer.data(),
				m_descriptionBuffer.size(),
				ImVec2(-FLT_MIN, descriptionHeight)
			);

			ImGui::EndTable();
		}

		if (!m_errorMessage.empty())
		{
			ImGui::Spacing();
			auto style = theme.GetStyle("colors.danger");
			ImGui::TextWrapped("%s", m_errorMessage.c_str());
		}
	}
	ImGui::EndChild();

	if (m_openPartnerPopup)
	{
		ImGui::OpenPopup("##SelectPartnerModal");
		m_openPartnerPopup = false;
	}
	RenderPartnerPickerModal();

	if (m_openParentPopup)
	{
		ImGui::OpenPopup("##SelectParentProductModal");
		m_openParentPopup = false;
	}
	RenderProductPickerModal(
		"##SelectParentProductModal",
		Tr("products.modal.select_parent", "Select Parent Product"),
		m_closeParentPopup,
		true
	);

	if (m_openReplacementPopup)
	{
		ImGui::OpenPopup("##SelectReplacementProductModal");
		m_openReplacementPopup = false;
	}
	RenderProductPickerModal(
		"##SelectReplacementProductModal",
		Tr("products.modal.select_replacement", "Select Replacement Product"),
		m_closeReplacementPopup,
		false
	);

	ImGui::Separator();
	ImGui::Spacing();

	if (auto style = theme.GetStyle("buttons.primary");
		ImGui::Button(std::format("{}##save_product", Tr("common.save", "Save")).c_str(), buttonSize))
	{
		const std::string trimmedName = TrimWhitespace(m_nameBuffer.data());
		const auto validFromOpt = ParseDate(m_validFromBuffer.data(), false);
		const auto validToOpt = ParseDate(m_validToBuffer.data(), true);

		if (trimmedName.empty())
		{
			m_errorMessage = Tr("products.validation.name_required", "Product name is required.");
		}
		else if (m_selectedPartnerGuid.empty())
		{
			m_errorMessage = Tr("products.validation.partner_required", "Partner is required.");
		}
		else if (m_selectedCurrencyGuid.empty())
		{
			m_errorMessage = Tr("products.validation.currency_required", "Currency is required.");
		}
		else if (m_price < 0.0)
		{
			m_errorMessage = Tr("products.validation.price_non_negative", "Price cannot be negative.");
		}
		else if (!validFromOpt.has_value() || !validToOpt.has_value())
		{
			m_errorMessage = Tr("products.validation.dates_format", "Valid From and Valid To must use YYYY-MM-DD format.");
		}
		else if (*validFromOpt > *validToOpt)
		{
			m_errorMessage = Tr("products.validation.dates_order", "Valid From date cannot be after Valid To date.");
		}
		else
		{
			m_errorMessage.clear();
			m_isSubmitting = true;

			if (is_edit_mode && m_product.has_value())
			{
				tb::dto::UpdateProductCommand cmd{
					.guid = m_product->guid,
					.name = trimmedName,
					.description = std::string(m_descriptionBuffer.data()),
					.valid_from = *validFromOpt,
					.valid_to = *validToOpt,
					.price = m_price,
					.currency_guid = m_selectedCurrencyGuid,
					.partner_guid = m_selectedPartnerGuid,
					.parent_guid = m_selectedParentGuid,
					.replaced_by_guid = m_selectedReplacedByGuid
				};

				GetProductStore().UpdateProduct(
					cmd,
					[this, alive = m_alive](const tb::ui::ProductStore::ProductResult& result) {
						if (!*alive)
						{
							return;
						}
						OnProductEdit(result);
					}
				);
			}
			else
			{
				tb::dto::CreateProductCommand cmd{
					.name = trimmedName,
					.description = std::string(m_descriptionBuffer.data()),
					.valid_from = *validFromOpt,
					.valid_to = *validToOpt,
					.price = m_price,
					.currency_guid = m_selectedCurrencyGuid,
					.partner_guid = m_selectedPartnerGuid,
					.parent_guid = m_selectedParentGuid
				};

				GetProductStore().CreateProduct(
					cmd,
					[this, alive = m_alive](const tb::ui::ProductStore::ProductResult& result) {
						if (!*alive)
						{
							return;
						}
						OnProductCreate(result);
					}
				);
			}
		}
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##cancel_product", Tr("common.cancel", "Cancel")).c_str(), buttonSize))
	{
		m_errorMessage.clear();
		if (is_edit_mode && m_openedFromView)
		{
			m_openedFromView = false;
			if (auto* productData = GetData<tb::ui::ProductViewData>())
			{
				productData->view_mode = tb::ui::ProductViewMode::View;
			}
		}
		else
		{
			Close();
		}
	}

	ImGui::EndDisabled();
}

void ProductsView::RenderPartnerPickerModal()
{
	const auto& theme = GetContext()->themeManager;
	ImGui::SetNextWindowSize(ImVec2(620.0f, 400.0f), ImGuiCond_Appearing);

	if (!ImGui::BeginPopupModal("##SelectPartnerModal", nullptr, ImGuiWindowFlags_NoSavedSettings))
	{
		return;
	}

	if (m_closePartnerPopup)
	{
		m_closePartnerPopup = false;
		ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		return;
	}

	ImGui::TextUnformatted(Tr("products.modal.select_partner", "Select Partner").c_str());
	ImGui::Separator();

	ImGui::SetNextItemWidth(260.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##partner_picker_search",
		Tr("partners.search.placeholder", "Search partners...").c_str(),
		m_partnerPickerSearchBuffer.data(),
		m_partnerPickerSearchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##partner_picker_search_btn", Tr("common.search", "Search")).c_str()) || submitSearch)
	{
		m_partnerPickerActiveSearch = TrimWhitespace(m_partnerPickerSearchBuffer.data());
		m_partnerPickerPage = 0;
		FetchPickerPartners(0);
	}

	if (!m_partnerPickerActiveSearch.empty() || m_partnerPickerSearchBuffer[0] != '\0')
	{
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("{}##partner_picker_clear_btn", Tr("common.clear", "Clear")).c_str()))
		{
			m_partnerPickerSearchBuffer[0] = '\0';
			m_partnerPickerActiveSearch.clear();
			m_partnerPickerPage = 0;
			FetchPickerPartners(0);
		}
	}

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImGuiTableFlags tableFlags =
		ImGuiTableFlags_Borders |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_ScrollY;

	if (ImGui::BeginTable("##PickerPartnersTable", 4, tableFlags, ImVec2(0.0f, -footerHeight)))
	{
		ImGui::TableSetupColumn(Tr("partners.field.name1", "Name 1").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.34f);
		ImGui::TableSetupColumn(Tr("partners.field.name2", "Name 2").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.26f);
		ImGui::TableSetupColumn(Tr("partners.field.name3", "Name 3").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.24f);
		ImGui::TableSetupColumn(Tr("common.actions", "Actions").c_str(), ImGuiTableColumnFlags_WidthFixed, 85.0f);
		ImGui::TableHeadersRow();

		for (const auto& candidate : m_partnerPickerItems)
		{
			ImGui::TableNextRow();
			ImGui::PushID(candidate.guid.c_str());

			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(candidate.name1.c_str());

			ImGui::TableSetColumnIndex(1);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(candidate.name2.empty() ? "-" : candidate.name2.c_str());
			}

			ImGui::TableSetColumnIndex(2);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(candidate.name3.empty() ? "-" : candidate.name3.c_str());
			}

			ImGui::TableSetColumnIndex(3);
			if (auto style = theme.GetStyle("buttons.primary");
				ImGui::SmallButton(Tr("common.choose", "Select").c_str()))
			{
				m_selectedPartnerGuid = candidate.guid;
				m_selectedPartnerName = FormatPartnerDisplayName(candidate);
				m_closePartnerPopup = true;
			}

			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	ImGui::Separator();
	const bool canPrev = !m_isLoadingPartnerPicker && m_partnerPickerPage > 0;
	const bool canNext = !m_isLoadingPartnerPicker && m_partnerPickerItems.size() == m_partnerPickerPageSize;

	ImGui::BeginDisabled(!canPrev);
	if (ImGui::Button(std::format("{}##partner_picker_prev", Tr("common.previous", "Previous")).c_str()))
	{
		FetchPickerPartners(m_partnerPickerPage - 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::Text("%s %u", Tr("common.page", "Page").c_str(), m_partnerPickerPage + 1);

	ImGui::SameLine();
	ImGui::BeginDisabled(!canNext);
	if (ImGui::Button(std::format("{}##partner_picker_next", Tr("common.next", "Next")).c_str()))
	{
		FetchPickerPartners(m_partnerPickerPage + 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##partner_picker_close", Tr("common.close", "Close")).c_str()))
	{
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}

void ProductsView::RenderProductPickerModal(
	const char* popup_id,
	const std::string& title,
	bool& close_flag,
	bool is_parent_picker)
{
	const auto& theme = GetContext()->themeManager;
	ImGui::SetNextWindowSize(ImVec2(620.0f, 400.0f), ImGuiCond_Appearing);

	if (!ImGui::BeginPopupModal(popup_id, nullptr, ImGuiWindowFlags_NoSavedSettings))
	{
		return;
	}

	if (close_flag)
	{
		close_flag = false;
		ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		return;
	}

	ImGui::TextUnformatted(title.c_str());
	ImGui::Separator();

	ImGui::SetNextItemWidth(260.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##picker_search",
		Tr("products.search.placeholder", "Search products...").c_str(),
		m_pickerSearchBuffer.data(),
		m_pickerSearchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##picker_search_btn", Tr("common.search", "Search")).c_str()) || submitSearch)
	{
		m_pickerActiveSearch = TrimWhitespace(m_pickerSearchBuffer.data());
		m_pickerPage = 0;
		FetchPickerProducts(0);
	}

	if (!m_pickerActiveSearch.empty() || m_pickerSearchBuffer[0] != '\0')
	{
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("{}##picker_clear_btn", Tr("common.clear", "Clear")).c_str()))
		{
			m_pickerSearchBuffer[0] = '\0';
			m_pickerActiveSearch.clear();
			m_pickerPage = 0;
			FetchPickerProducts(0);
		}
	}

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImGuiTableFlags tableFlags =
		ImGuiTableFlags_Borders |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_ScrollY;

	if (ImGui::BeginTable("##PickerProductsTable", 4, tableFlags, ImVec2(0.0f, -footerHeight)))
	{
		ImGui::TableSetupColumn(Tr("products.field.name", "Name").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.36f);
		ImGui::TableSetupColumn(Tr("products.field.partner", "Partner").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.28f);
		ImGui::TableSetupColumn(Tr("products.field.price", "Price").c_str(), ImGuiTableColumnFlags_WidthFixed, 100.0f);
		ImGui::TableSetupColumn(Tr("common.actions", "Actions").c_str(), ImGuiTableColumnFlags_WidthFixed, 85.0f);
		ImGui::TableHeadersRow();

		for (const auto& candidate : m_pickerProducts)
		{
			// Prevent selecting the edited product itself (or its descendants when picking a parent).
			const bool isSelf = m_product.has_value() && candidate.guid == m_product->guid;
			const bool isInvalid = isSelf || (is_parent_picker && IsInvalidParentCandidate(candidate));

			ImGui::TableNextRow();
			ImGui::PushID(candidate.guid.c_str());

			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(candidate.name.c_str());

			ImGui::TableSetColumnIndex(1);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(candidate.partner_name.empty() ? "-" : candidate.partner_name.c_str());
			}

			ImGui::TableSetColumnIndex(2);
			const std::string currencyTag = !candidate.currency_symbol.empty() ? candidate.currency_symbol : candidate.currency_code;
			ImGui::TextUnformatted(std::format("{:.2f} {}", candidate.price, currencyTag).c_str());

			ImGui::TableSetColumnIndex(3);
			ImGui::BeginDisabled(isInvalid);
			if (auto style = theme.GetStyle("buttons.primary");
				ImGui::SmallButton(Tr("common.choose", "Select").c_str()))
			{
				if (is_parent_picker)
				{
					m_selectedParentGuid = candidate.guid;
					m_selectedParentName = candidate.name;
					// Automatically inherit the selected parent product's Partner.
					if (!candidate.partner_guid.empty())
					{
						m_selectedPartnerGuid = candidate.partner_guid;
						m_selectedPartnerName = candidate.partner_name;
					}
				}
				else
				{
					m_selectedReplacedByGuid = candidate.guid;
					m_selectedReplacedByName = candidate.name;
				}
				close_flag = true;
			}
			ImGui::EndDisabled();

			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	ImGui::Separator();
	const bool canPrev = !m_isLoadingPicker && m_pickerPage > 0;
	const bool canNext = !m_isLoadingPicker && m_pickerProducts.size() == m_pickerPageSize;

	ImGui::BeginDisabled(!canPrev);
	if (ImGui::Button(std::format("{}##picker_prev", Tr("common.previous", "Previous")).c_str()))
	{
		FetchPickerProducts(m_pickerPage - 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::Text("%s %u", Tr("common.page", "Page").c_str(), m_pickerPage + 1);

	ImGui::SameLine();
	ImGui::BeginDisabled(!canNext);
	if (ImGui::Button(std::format("{}##picker_next", Tr("common.next", "Next")).c_str()))
	{
		FetchPickerProducts(m_pickerPage + 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##picker_close", Tr("common.close", "Close")).c_str()))
	{
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}

void ProductsView::FetchAllProducts(bool force_refresh)
{
	m_hasFetchedInitialTree = true;
	m_isLoadingList = true;
	m_pendingTreeProducts.clear();
	++m_treeLoadGeneration;

	FetchProductTreeBatch(0, m_treeLoadGeneration, force_refresh);
}

void ProductsView::FetchProductTreeBatch(std::uint32_t batch_page, std::uint64_t request_token, bool force_refresh)
{
	tb::dto::QueryProductCommand filter{};
	filter.search_term = m_activeSearchTerm;
	filter.root_only = m_filterRootOnly;
	if (m_filterValidOnly)
	{
		filter.valid_at = std::chrono::system_clock::now();
	}

	GetProductStore().GetPage(
		batch_page,
		kTreeFetchBatchSize,
		[this, alive = m_alive, batch_page, request_token](const tb::ui::ProductStore::ProductListResult& result) {
			if (!*alive || request_token != m_treeLoadGeneration)
			{
				return;
			}

			if (result.error)
			{
				m_isLoadingList = false;
				m_pendingTreeProducts.clear();
				m_errorMessage = result.error_message;
				return;
			}

			m_pendingTreeProducts.insert(
				m_pendingTreeProducts.end(),
				result.data.begin(),
				result.data.end()
			);

			if (result.data.size() == kTreeFetchBatchSize)
			{
				FetchProductTreeBatch(batch_page + 1, request_token, false);
				return;
			}

			m_isLoadingList = false;
			m_errorMessage.clear();
			m_allProducts = std::move(m_pendingTreeProducts);
			m_pendingTreeProducts.clear();
			RebuildTree();

			auto& store = GetProductStore();
			m_hadTotalCount = store.HasTotalCount();
			m_lastKnownTotalCount = store.GetTotalCount();
		},
		filter,
		force_refresh
	);
}

void ProductsView::RebuildTree()
{
	m_productIndexByGuid.clear();
	m_childrenByParentGuid.clear();
	m_rootProductIndices.clear();

	m_productIndexByGuid.reserve(m_allProducts.size());
	for (std::size_t i = 0; i < m_allProducts.size(); ++i)
	{
		m_productIndexByGuid[m_allProducts[i].guid] = i;
	}

	for (std::size_t i = 0; i < m_allProducts.size(); ++i)
	{
		const auto& product = m_allProducts[i];
		if (!product.parent_guid.empty() && m_productIndexByGuid.contains(product.parent_guid))
		{
			m_childrenByParentGuid[product.parent_guid].push_back(i);
		}
		else
		{
			m_rootProductIndices.push_back(i);
		}
	}

	std::erase_if(m_expandedGuids, [this](const std::string& guid) {
		return !m_productIndexByGuid.contains(guid);
		});

	const std::uint32_t totalPages = GetRootTotalPages();
	if (totalPages == 0)
	{
		m_currentPage = 0;
	}
	else if (m_currentPage >= totalPages)
	{
		m_currentPage = totalPages - 1;
	}
}

void ProductsView::FetchPickerPartners(std::uint32_t page)
{
	m_isLoadingPartnerPicker = true;
	m_partnerPickerPage = page;

	tb::dto::QueryPartnerCommand filter{};
	filter.search_term = m_partnerPickerActiveSearch;

	GetPartnerStore().GetPage(
		page,
		m_partnerPickerPageSize,
		[this, alive = m_alive, requestedPage = page](const tb::ui::PartnerStore::PartnerListResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingPartnerPicker = false;
			if (!result.error)
			{
				m_partnerPickerPage = requestedPage;
				m_partnerPickerItems = result.data;
			}
		},
		filter
	);
}

void ProductsView::FetchPickerProducts(std::uint32_t page)
{
	m_isLoadingPicker = true;
	m_pickerPage = page;

	tb::dto::QueryProductCommand filter{};
	filter.search_term = m_pickerActiveSearch;

	GetProductStore().GetPage(
		page,
		m_pickerPageSize,
		[this, alive = m_alive, requestedPage = page](const tb::ui::ProductStore::ProductListResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingPicker = false;
			if (!result.error)
			{
				m_pickerPage = requestedPage;
				m_pickerProducts = result.data;
			}
		},
		filter
	);
}

void ProductsView::LoadProductForDetail(const std::string& guid)
{
	m_productLoadRequested = true;
	m_isLoadingProduct = true;

	GetProductStore().GetProduct(
		guid,
		[this, alive = m_alive](const tb::ui::ProductStore::ProductResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingProduct = false;
			if (result.error)
			{
				m_errorMessage = result.error_message;
				return;
			}

			m_errorMessage.clear();
			m_product = result.data;
			PopulateFormFromProduct(*m_product);
		}
	);
}

void ProductsView::LoadFormLookups()
{
	m_lookupsLoaded = true;

	GetCurrencyStore().GetPage(
		0,
		200,
		[this, alive = m_alive](const tb::ui::CurrencyStore::CurrencyListResult& result) {
			if (!*alive || result.error)
			{
				return;
			}

			m_currencies = result.data;
			if (m_selectedCurrencyGuid.empty() && !m_currencies.empty())
			{
				m_selectedCurrencyGuid = m_currencies.front().guid;
			}
		}
	);
}

void ProductsView::PopulateFormFromProduct(const tb::dto::Product& product)
{
	CopyToBuffer(product.name, m_nameBuffer);
	CopyToBuffer(product.description, m_descriptionBuffer);
	CopyToBuffer(FormatDate(product.valid_from), m_validFromBuffer);
	CopyToBuffer(FormatDate(product.valid_to), m_validToBuffer);
	m_price = product.price;

	m_selectedCurrencyGuid = product.currency_guid;
	m_selectedPartnerGuid = product.partner_guid;
	m_selectedPartnerName = product.partner_name;
	m_selectedParentGuid = product.parent_guid;
	m_selectedParentName = product.parent_name;
	m_selectedReplacedByGuid = product.replaced_by_guid;
	m_selectedReplacedByName = product.replaced_by_name;
}

void ProductsView::ResetFormForCreate()
{
	m_nameBuffer[0] = '\0';
	m_descriptionBuffer[0] = '\0';
	CopyToBuffer(TodayDateString(), m_validFromBuffer);
	CopyToBuffer("2099-12-31", m_validToBuffer);
	m_price = 0.0;

	m_selectedCurrencyGuid.clear();
	m_selectedPartnerGuid.clear();
	m_selectedPartnerName.clear();
	m_selectedParentGuid.clear();
	m_selectedParentName.clear();
	m_selectedReplacedByGuid.clear();
	m_selectedReplacedByName.clear();
	m_errorMessage.clear();
}

void ProductsView::OnProductCreate(const tb::ui::ProductStore::ProductResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	Close();
}

void ProductsView::OnProductEdit(const tb::ui::ProductStore::ProductResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	m_errorMessage.clear();
	m_product = result.data;

	if (m_openedFromView)
	{
		m_openedFromView = false;
		if (auto* productData = GetData<tb::ui::ProductViewData>())
		{
			productData->view_mode = tb::ui::ProductViewMode::View;
		}
	}
	else
	{
		Close();
	}
}

std::uint32_t ProductsView::GetRootTotalPages() const noexcept
{
	if (m_pageSize == 0 || m_rootProductIndices.empty())
	{
		return 0;
	}

	return static_cast<std::uint32_t>((m_rootProductIndices.size() + m_pageSize - 1) / m_pageSize);
}

bool ProductsView::IsInvalidParentCandidate(const tb::dto::Product& candidate) const noexcept
{
	if (!m_product.has_value())
	{
		return false;
	}

	// Walk parent links upward to detect direct or indirect descendants of m_product.
	std::string parentId = candidate.parent_guid;
	const std::size_t maxSteps = std::max(m_allProducts.size(), m_pickerProducts.size());
	for (std::size_t guard = 0; !parentId.empty() && guard < maxSteps; ++guard)
	{
		if (parentId == m_product->guid)
		{
			return true;
		}

		if (const auto allIt = m_productIndexByGuid.find(parentId); allIt != m_productIndexByGuid.end())
		{
			parentId = m_allProducts[allIt->second].parent_guid;
			continue;
		}

		const auto pickerIt = std::find_if(
			m_pickerProducts.begin(),
			m_pickerProducts.end(),
			[&parentId](const tb::dto::Product& item) { return item.guid == parentId; }
		);
		if (pickerIt == m_pickerProducts.end())
		{
			break;
		}
		parentId = pickerIt->parent_guid;
	}

	return false;
}

tb::ui::BookStore& ProductsView::GetBookStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::BookStore>();
}

tb::ui::ProductStore& ProductsView::GetProductStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::ProductStore>();
}

tb::ui::PartnerStore& ProductsView::GetPartnerStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::PartnerStore>();
}

tb::ui::CurrencyStore& ProductsView::GetCurrencyStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::CurrencyStore>();
}

std::string ProductsView::Tr(std::string_view key, std::string_view fallback) const
{
	if (GetContext() && GetContext()->i18n.HasKey(key))
	{
		return GetContext()->i18n.GetText(key);
	}
	return std::string(fallback);
}

} // ns tb::ui