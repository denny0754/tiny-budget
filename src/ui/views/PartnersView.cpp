#include "events/PushView.hpp"
#include "ui/views/PartnersView.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <chrono>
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

} // ns

namespace tb::ui
{

PartnersView::PartnersView(
	std::unique_ptr<tb::ui::ViewContext> context,
	std::unique_ptr<tb::ui::ViewData> data
)
	: GenericView(std::move(context), std::move(data))
{
}

PartnersView::~PartnersView()
{
	*m_alive = false;
}

void PartnersView::Update()
{
	auto* partnerData = GetData<tb::ui::PartnerViewData>();
	if (!partnerData)
	{
		return;
	}

	const auto& activeBook = GetBookStore().GetActiveBook();
	const std::string currentBookGuid = activeBook.has_value() ? activeBook->guid : std::string{};

	if (partnerData->view_mode == tb::ui::PartnerViewMode::List)
	{
		if (!activeBook.has_value())
		{
			m_loadedBookGuid.clear();
			m_partners.clear();
			m_hasFetchedInitialPage = false;
			return;
		}

		if (currentBookGuid != m_loadedBookGuid)
		{
			m_loadedBookGuid = currentBookGuid;
			m_currentPage = 0;
			m_hasFetchedInitialPage = false;
		}

		if (!m_hasFetchedInitialPage && !m_isLoadingList)
		{
			FetchPage(0);
			return;
		}

		// Re-fetch when another PartnersView mutates or invalidates PartnerStore's cache.
		auto& store = GetPartnerStore();
		const bool hasTotalCount = store.HasTotalCount();
		const std::uint64_t totalCount = store.GetTotalCount();
		if (!m_isLoadingList && (hasTotalCount != m_hadTotalCount || (hasTotalCount && totalCount != m_lastKnownTotalCount)))
		{
			const std::uint32_t totalPages = store.GetTotalPages(m_pageSize);
			if (totalPages > 0 && m_currentPage >= totalPages)
			{
				m_currentPage = totalPages - 1;
			}
			else if (totalPages == 0)
			{
				m_currentPage = 0;
			}
			FetchPage(m_currentPage);
		}
	}
	else if (partnerData->view_mode == tb::ui::PartnerViewMode::Create)
	{
		if (currentBookGuid != m_loadedBookGuid)
		{
			m_loadedBookGuid = currentBookGuid;
			ResetFormForCreate();
		}
	}
	else if (partnerData->view_mode == tb::ui::PartnerViewMode::View || partnerData->view_mode == tb::ui::PartnerViewMode::Edit)
	{
		if (!m_partnerLoadRequested && !m_partner.has_value())
		{
			m_loadedBookGuid = currentBookGuid;
			if (partnerData->partner_guid.has_value() && !partnerData->partner_guid->empty())
			{
				LoadPartnerForDetail(*partnerData->partner_guid);
			}
			else
			{
				m_partnerLoadRequested = true;
				m_errorMessage = Tr("partners.error.missing_id", "Missing partner identifier.");
			}
		}
	}
}

tb::ui::LayerType PartnersView::GetLayerType()
{
	return tb::ui::LayerType::User;
}

void PartnersView::Render()
{
	auto* partnerData = GetData<tb::ui::PartnerViewData>();
	if (!partnerData)
	{
		TB_LOG_CORE_CRT("Partner data is null. Render is cancelled.");
		Close();
		return;
	}

	std::string visibleTitle;
	ImVec2 initialSize(540.0f, 360.0f);
	ImVec2 minSize(420.0f, 260.0f);

	switch (partnerData->view_mode)
	{
	case tb::ui::PartnerViewMode::List:
	visibleTitle = Tr("partners.window.list", "Partners");
	initialSize = ImVec2(960.0f, 540.0f);
	minSize = ImVec2(700.0f, 340.0f);
	break;
	case tb::ui::PartnerViewMode::View:
	visibleTitle = m_partner.has_value()
		? std::format("{} - {}", Tr("partners.window.view", "Partner Details"), m_partner->name1)
		: Tr("partners.window.view", "Partner Details");
	initialSize = ImVec2(540.0f, 360.0f);
	break;
	case tb::ui::PartnerViewMode::Edit:
	visibleTitle = m_partner.has_value()
		? std::format("{} - {}", Tr("partners.window.edit", "Edit Partner"), m_partner->name1)
		: Tr("partners.window.edit", "Edit Partner");
	initialSize = ImVec2(540.0f, 340.0f);
	break;
	case tb::ui::PartnerViewMode::Create:
	visibleTitle = Tr("partners.window.create", "Create Partner");
	initialSize = ImVec2(540.0f, 340.0f);
	break;
	}

	// Suffix with the instance view GUID so multiple open windows never collide
	// and in-place View <-> Edit switches preserve window geometry and state.
	const std::string windowTitle = std::format("{}###PartnersView_{}", visibleTitle, GetViewGuid());

	ImGui::SetNextWindowSize(initialSize, ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(minSize, ImVec2(FLT_MAX, FLT_MAX));

	bool open = !ShouldClose();
	if (ImGui::Begin(windowTitle.c_str(), &open))
	{
		switch (partnerData->view_mode)
		{
		case tb::ui::PartnerViewMode::Create:
		RenderCreateMode();
		break;
		case tb::ui::PartnerViewMode::Edit:
		RenderEditMode();
		break;
		case tb::ui::PartnerViewMode::View:
		RenderViewMode();
		break;
		case tb::ui::PartnerViewMode::List:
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

void PartnersView::RenderListMode()
{
	auto& store = GetPartnerStore();
	const auto& theme = GetContext()->themeManager;

	if (!GetBookStore().HasActiveBook())
	{
		auto style = theme.GetStyle("text.muted");
		ImGui::TextWrapped(
			"%s",
			Tr("partners.warning.no_active_book", "Please open a book first to manage its partners.").c_str()
		);
		return;
	}

	if (auto style = theme.GetStyle("buttons.primary");
		ImGui::Button(std::format("{}##create_partner", Tr("partners.action.create", "Create")).c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			PartnersView,
			std::make_unique<tb::ui::PartnerViewData>(tb::ui::PartnerViewMode::Create)
		);
	}

	ImGui::SameLine();
	ImGui::SetNextItemWidth(240.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##partner_search",
		Tr("partners.search.placeholder", "Search partners...").c_str(),
		m_searchBuffer.data(),
		m_searchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##search_partners", Tr("common.search", "Search")).c_str()) || submitSearch)
	{
		m_activeSearchTerm = TrimWhitespace(m_searchBuffer.data());
		m_currentPage = 0;
		FetchPage(0);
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
			FetchPage(0);
		}
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(m_isLoadingList);
	if (ImGui::Button(std::format("{}##refresh_partners", Tr("common.refresh", "Refresh")).c_str()))
	{
		FetchPage(m_currentPage, true);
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
	if (ImGui::BeginTable("PartnersTable", 5, tableFlags, ImVec2(0.0f, -footerHeight)))
	{
		ImGui::TableSetupColumn(Tr("partners.field.name1", "Name 1").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.30f);
		ImGui::TableSetupColumn(Tr("partners.field.name2", "Name 2").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.24f);
		ImGui::TableSetupColumn(Tr("partners.field.name3", "Name 3").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.22f);
		ImGui::TableSetupColumn(Tr("partners.field.updated_on", "Updated On").c_str(), ImGuiTableColumnFlags_WidthFixed, 130.0f);
		ImGui::TableSetupColumn(Tr("common.actions", "Actions").c_str(), ImGuiTableColumnFlags_WidthFixed, 180.0f);
		ImGui::TableHeadersRow();

		for (const auto& partner : m_partners)
		{
			ImGui::TableNextRow();
			ImGui::PushID(partner.guid.c_str());

			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(partner.name1.c_str());

			ImGui::TableSetColumnIndex(1);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(partner.name2.empty() ? "-" : partner.name2.c_str());
			}

			ImGui::TableSetColumnIndex(2);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(partner.name3.empty() ? "-" : partner.name3.c_str());
			}

			ImGui::TableSetColumnIndex(3);
			{
				auto style = theme.GetStyle("text.muted");
				const std::string updatedStr = FormatTimestamp(partner.updated_on);
				ImGui::TextUnformatted(updatedStr.c_str());
			}

			ImGui::TableSetColumnIndex(4);
			if (ImGui::SmallButton(Tr("common.view", "View").c_str()))
			{
				TB_CREATE_PUSH_VIEW_EVENT_CMD(
					GetContext()->eventDispatcher,
					PartnersView,
					std::make_unique<tb::ui::PartnerViewData>(tb::ui::PartnerViewMode::View, partner.guid)
				);
			}

			ImGui::SameLine();
			if (auto style = theme.GetStyle("buttons.secondary");
				ImGui::SmallButton(Tr("common.edit", "Edit").c_str()))
			{
				TB_CREATE_PUSH_VIEW_EVENT_CMD(
					GetContext()->eventDispatcher,
					PartnersView,
					std::make_unique<tb::ui::PartnerViewData>(tb::ui::PartnerViewMode::Edit, partner.guid)
				);
			}

			ImGui::SameLine();
			if (auto style = theme.GetStyle("buttons.danger");
				ImGui::SmallButton(Tr("common.delete", "Delete").c_str()))
			{
				m_pendingDeleteGuid = partner.guid;
				m_pendingDeleteName = partner.name1;
				m_openDeletePopup = true;
				m_closeDeletePopup = false;
			}

			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	if (m_openDeletePopup)
	{
		ImGui::OpenPopup("##ConfirmDeletePartnerModal");
		m_openDeletePopup = false;
	}

	if (ImGui::BeginPopupModal("##ConfirmDeletePartnerModal", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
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
				Tr("partners.delete.confirm_prompt", "Are you sure you want to delete"),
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
			store.DeletePartner(
				targetGuid,
				[this, alive = m_alive](const tb::ui::PartnerStore::DeletePartnerResult& result) {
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
						if (m_partners.size() == 1 && m_currentPage > 0)
						{
							--m_currentPage;
						}
						FetchPage(m_currentPage);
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

	// Pagination footer
	ImGui::Separator();
	const bool hasExactTotal = store.HasTotalCount();
	const std::uint32_t totalPages = hasExactTotal ? std::max<std::uint32_t>(1, store.GetTotalPages(m_pageSize)) : 0;

	const bool canGoPrev = !m_isLoadingList && m_currentPage > 0;
	const bool canGoNext = !m_isLoadingList && (
		hasExactTotal
		? ((m_currentPage + 1) < totalPages)
		: (m_partners.size() == m_pageSize)
		);

	ImGui::BeginDisabled(!canGoPrev);
	if (ImGui::Button(std::format("{}##prev_page", Tr("common.previous", "Previous")).c_str()))
	{
		FetchPage(m_currentPage - 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	{
		auto style = theme.GetStyle("text.muted");
		if (hasExactTotal)
		{
			ImGui::Text(
				"%s",
				std::format(
					"{} {} / {} ({} {})",
					Tr("common.page", "Page"),
					m_currentPage + 1,
					totalPages,
					store.GetTotalCount(),
					Tr("partners.total_suffix", "total")
				).c_str()
			);
		}
		else
		{
			ImGui::Text("%s %u", Tr("common.page", "Page").c_str(), m_currentPage + 1);
		}
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(!canGoNext);
	if (ImGui::Button(std::format("{}##next_page", Tr("common.next", "Next")).c_str()))
	{
		FetchPage(m_currentPage + 1);
	}
	ImGui::EndDisabled();

	if (m_isLoadingList)
	{
		ImGui::SameLine();
		auto style = theme.GetStyle("text.muted");
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
	}
}

void PartnersView::RenderViewMode()
{
	const auto& theme = GetContext()->themeManager;

	if (m_isLoadingPartner)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	if (!m_partner.has_value())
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

	const auto& partner = *m_partner;

	if (ImGui::BeginChild("##ViewDetailsRegion", ImVec2(0.0f, -footerHeight)))
	{
		const ImGuiTableFlags detailTableFlags =
			ImGuiTableFlags_BordersInnerH |
			ImGuiTableFlags_PadOuterX |
			ImGuiTableFlags_SizingFixedFit;

		if (ImGui::BeginTable("##PartnerViewTable", 2, detailTableFlags))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 130.0f);
			ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

			auto renderRow = [](const std::string& label, const std::string& value) {
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::TextUnformatted(label.c_str());
				ImGui::TableSetColumnIndex(1);
				ImGui::TextWrapped("%s", value.empty() ? "-" : value.c_str());
				};

			renderRow(Tr("partners.field.name1", "Name 1"), partner.name1);
			renderRow(Tr("partners.field.name2", "Name 2"), partner.name2);
			renderRow(Tr("partners.field.name3", "Name 3"), partner.name3);
			renderRow(Tr("partners.field.book", "Book"), partner.book_name);
			renderRow(Tr("partners.field.created_on", "Created On"), FormatTimestamp(partner.created_on));
			renderRow(Tr("partners.field.updated_on", "Updated On"), FormatTimestamp(partner.updated_on));

			ImGui::EndTable();
		}
	}
	ImGui::EndChild();

	ImGui::Separator();
	ImGui::Spacing();

	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##switch_to_edit", Tr("common.edit", "Edit")).c_str(), buttonSize))
	{
		if (auto* partnerData = GetData<tb::ui::PartnerViewData>())
		{
			m_errorMessage.clear();
			PopulateFormFromPartner(partner);
			m_openedFromView = true;
			partnerData->view_mode = tb::ui::PartnerViewMode::Edit;
		}
	}

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##close_view", Tr("common.close", "Close")).c_str(), buttonSize))
	{
		Close();
	}
}

void PartnersView::RenderEditMode()
{
	const auto& theme = GetContext()->themeManager;

	if (m_isLoadingPartner)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	if (!m_partner.has_value())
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

	RenderPartnerForm(true);
}

void PartnersView::RenderCreateMode()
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
				Tr("partners.warning.no_active_book", "Please open a book first to manage its partners.").c_str()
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

	RenderPartnerForm(false);
}

void PartnersView::RenderPartnerForm(bool is_edit_mode)
{
	const auto& theme = GetContext()->themeManager;
	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	ImGui::BeginDisabled(m_isSubmitting);

	if (ImGui::BeginChild("##PartnerFormRegion", ImVec2(0.0f, -footerHeight)))
	{
		if (ImGui::BeginTable("##PartnerFormTable", 2, ImGuiTableFlags_PadOuterX | ImGuiTableFlags_SizingFixedFit))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 130.0f);
			ImGui::TableSetupColumn("Input", ImGuiTableColumnFlags_WidthStretch);

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("partners.field.name1", "Name 1").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##partner_name1", m_name1Buffer.data(), m_name1Buffer.size());

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("partners.field.name2", "Name 2").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##partner_name2", m_name2Buffer.data(), m_name2Buffer.size());

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("partners.field.name3", "Name 3").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##partner_name3", m_name3Buffer.data(), m_name3Buffer.size());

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

	ImGui::Separator();
	ImGui::Spacing();

	if (auto style = theme.GetStyle("buttons.primary");
		ImGui::Button(std::format("{}##save_partner", Tr("common.save", "Save")).c_str(), buttonSize))
	{
		const std::string trimmedName1 = TrimWhitespace(m_name1Buffer.data());
		const std::string trimmedName2 = TrimWhitespace(m_name2Buffer.data());
		const std::string trimmedName3 = TrimWhitespace(m_name3Buffer.data());

		if (trimmedName1.empty())
		{
			m_errorMessage = Tr("partners.validation.name1_required", "Partner primary name (Name 1) is required.");
		}
		else
		{
			m_errorMessage.clear();
			m_isSubmitting = true;

			if (is_edit_mode && m_partner.has_value())
			{
				tb::dto::UpdatePartnerCommand cmd{
					.guid = m_partner->guid,
					.name1 = trimmedName1,
					.name2 = trimmedName2,
					.name3 = trimmedName3
				};

				GetPartnerStore().UpdatePartner(
					cmd,
					[this, alive = m_alive](const tb::ui::PartnerStore::PartnerResult& result) {
						if (!*alive)
						{
							return;
						}
						OnPartnerEdit(result);
					}
				);
			}
			else
			{
				tb::dto::CreatePartnerCommand cmd{
					.name1 = trimmedName1,
					.name2 = trimmedName2,
					.name3 = trimmedName3
				};

				GetPartnerStore().CreatePartner(
					cmd,
					[this, alive = m_alive](const tb::ui::PartnerStore::PartnerResult& result) {
						if (!*alive)
						{
							return;
						}
						OnPartnerCreate(result);
					}
				);
			}
		}
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##cancel_partner", Tr("common.cancel", "Cancel")).c_str(), buttonSize))
	{
		m_errorMessage.clear();
		if (is_edit_mode && m_openedFromView)
		{
			m_openedFromView = false;
			if (auto* partnerData = GetData<tb::ui::PartnerViewData>())
			{
				partnerData->view_mode = tb::ui::PartnerViewMode::View;
			}
		}
		else
		{
			Close();
		}
	}

	ImGui::EndDisabled();
}

void PartnersView::FetchPage(std::uint32_t page, bool force_refresh)
{
	m_hasFetchedInitialPage = true;
	m_isLoadingList = true;
	m_currentPage = page;

	tb::dto::QueryPartnerCommand filter{};
	filter.search_term = m_activeSearchTerm;

	GetPartnerStore().GetPage(
		page,
		m_pageSize,
		[this, alive = m_alive, requestedPage = page](const tb::ui::PartnerStore::PartnerListResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingList = false;
			if (result.error)
			{
				m_errorMessage = result.error_message;
				return;
			}

			m_errorMessage.clear();
			m_currentPage = requestedPage;
			m_partners = result.data;

			auto& store = GetPartnerStore();
			m_hadTotalCount = store.HasTotalCount();
			m_lastKnownTotalCount = store.GetTotalCount();
		},
		filter,
		force_refresh
	);
}

void PartnersView::LoadPartnerForDetail(const std::string& guid)
{
	m_partnerLoadRequested = true;
	m_isLoadingPartner = true;

	GetPartnerStore().GetPartner(
		guid,
		[this, alive = m_alive](const tb::ui::PartnerStore::PartnerResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingPartner = false;
			if (result.error)
			{
				m_errorMessage = result.error_message;
				return;
			}

			m_errorMessage.clear();
			m_partner = result.data;
			PopulateFormFromPartner(*m_partner);
		}
	);
}

void PartnersView::PopulateFormFromPartner(const tb::dto::Partner& partner)
{
	CopyToBuffer(partner.name1, m_name1Buffer);
	CopyToBuffer(partner.name2, m_name2Buffer);
	CopyToBuffer(partner.name3, m_name3Buffer);
}

void PartnersView::ResetFormForCreate()
{
	m_name1Buffer[0] = '\0';
	m_name2Buffer[0] = '\0';
	m_name3Buffer[0] = '\0';
	m_errorMessage.clear();
}

void PartnersView::OnPartnerCreate(const tb::ui::PartnerStore::PartnerResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	Close();
}

void PartnersView::OnPartnerEdit(const tb::ui::PartnerStore::PartnerResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	m_errorMessage.clear();
	m_partner = result.data;

	if (m_openedFromView)
	{
		m_openedFromView = false;
		if (auto* partnerData = GetData<tb::ui::PartnerViewData>())
		{
			partnerData->view_mode = tb::ui::PartnerViewMode::View;
		}
	}
	else
	{
		Close();
	}
}

tb::ui::BookStore& PartnersView::GetBookStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::BookStore>();
}

tb::ui::PartnerStore& PartnersView::GetPartnerStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::PartnerStore>();
}

std::string PartnersView::Tr(std::string_view key, std::string_view fallback) const
{
	if (GetContext() && GetContext()->i18n.HasKey(key))
	{
		return GetContext()->i18n.GetText(key);
	}
	return std::string(fallback);
}

} // ns tb::ui	