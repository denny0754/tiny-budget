#include "events/PushView.hpp"
#include "ui/views/AccountsView.hpp"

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

std::string FormatAccountTypeDisplay(const std::string& code, const std::string& label)
{
	if (!label.empty() && label != code)
	{
		return std::format("{} - {}", code, label);
	}
	return code;
}

std::string FormatAccountTypeDisplay(const tb::dto::AccountType& account_type)
{
	return FormatAccountTypeDisplay(account_type.code, account_type.label);
}

} // ns

namespace tb::ui
{

AccountsView::AccountsView(
	std::unique_ptr<tb::ui::ViewContext> context,
	std::unique_ptr<tb::ui::ViewData> data
)
	: GenericView(std::move(context), std::move(data))
{
}

AccountsView::~AccountsView()
{
	*m_alive = false;
}

void AccountsView::Update()
{
	auto* accountData = GetData<tb::ui::AccountViewData>();
	if (!accountData)
	{
		return;
	}

	const auto& activeBook = GetBookStore().GetActiveBook();
	const std::string currentBookGuid = activeBook.has_value() ? activeBook->guid : std::string{};

	if (accountData->view_mode == tb::ui::AccountViewMode::List)
	{
		if (!activeBook.has_value())
		{
			m_loadedBookGuid.clear();
			m_accounts.clear();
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

		// Re-fetch when another AccountsView mutates or invalidates AccountStore's cache.
		auto& store = GetAccountStore();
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
	else if (accountData->view_mode == tb::ui::AccountViewMode::Create)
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
	else if (accountData->view_mode == tb::ui::AccountViewMode::View || accountData->view_mode == tb::ui::AccountViewMode::Edit)
	{
		if (!m_accountLoadRequested && !m_account.has_value())
		{
			m_loadedBookGuid = currentBookGuid;
			if (accountData->account_guid.has_value() && !accountData->account_guid->empty())
			{
				LoadAccountForDetail(*accountData->account_guid);
			}
			else
			{
				m_accountLoadRequested = true;
				m_errorMessage = Tr("accounts.error.missing_id", "Missing account identifier.");
			}
		}

		if (accountData->view_mode == tb::ui::AccountViewMode::Edit && activeBook.has_value() && !m_lookupsLoaded)
		{
			LoadFormLookups();
		}
	}
}

tb::ui::LayerType AccountsView::GetLayerType()
{
	return tb::ui::LayerType::User;
}

void AccountsView::Render()
{
	auto* accountData = GetData<tb::ui::AccountViewData>();
	if (!accountData)
	{
		TB_LOG_CORE_CRT("Account data is null. Render is cancelled.");
		Close();
		return;
	}

	std::string visibleTitle;
	ImVec2 initialSize(540.0f, 380.0f);
	ImVec2 minSize(420.0f, 280.0f);

	switch (accountData->view_mode)
	{
	case tb::ui::AccountViewMode::List:
	visibleTitle = Tr("accounts.window.list", "Accounts");
	initialSize = ImVec2(1040.0f, 540.0f);
	minSize = ImVec2(760.0f, 340.0f);
	break;
	case tb::ui::AccountViewMode::View:
	visibleTitle = m_account.has_value()
		? std::format("{} - {}", Tr("accounts.window.view", "Account Details"), m_account->name1)
		: Tr("accounts.window.view", "Account Details");
	initialSize = ImVec2(540.0f, 380.0f);
	break;
	case tb::ui::AccountViewMode::Edit:
	visibleTitle = m_account.has_value()
		? std::format("{} - {}", Tr("accounts.window.edit", "Edit Account"), m_account->name1)
		: Tr("accounts.window.edit", "Edit Account");
	initialSize = ImVec2(540.0f, 360.0f);
	break;
	case tb::ui::AccountViewMode::Create:
	visibleTitle = Tr("accounts.window.create", "Create Account");
	initialSize = ImVec2(540.0f, 360.0f);
	break;
	}

	// Suffix with the instance view GUID so multiple open windows never collide
	// and in-place View <-> Edit switches preserve window geometry and state.
	const std::string windowTitle = std::format("{}###AccountsView_{}", visibleTitle, GetViewGuid());

	ImGui::SetNextWindowSize(initialSize, ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(minSize, ImVec2(FLT_MAX, FLT_MAX));

	bool open = !ShouldClose();
	if (ImGui::Begin(windowTitle.c_str(), &open))
	{
		switch (accountData->view_mode)
		{
		case tb::ui::AccountViewMode::Create:
		RenderCreateMode();
		break;
		case tb::ui::AccountViewMode::Edit:
		RenderEditMode();
		break;
		case tb::ui::AccountViewMode::View:
		RenderViewMode();
		break;
		case tb::ui::AccountViewMode::List:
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

void AccountsView::RenderListMode()
{
	auto& store = GetAccountStore();
	const auto& theme = GetContext()->themeManager;

	if (!GetBookStore().HasActiveBook())
	{
		auto style = theme.GetStyle("text.muted");
		ImGui::TextWrapped(
			"%s",
			Tr("accounts.warning.no_active_book", "Please open a book first to manage its accounts.").c_str()
		);
		return;
	}

	if (auto style = theme.GetStyle("buttons.primary");
		ImGui::Button(std::format("{}##create_account", Tr("accounts.action.create", "Create")).c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			AccountsView,
			std::make_unique<tb::ui::AccountViewData>(tb::ui::AccountViewMode::Create)
		);
	}

	ImGui::SameLine();
	ImGui::SetNextItemWidth(240.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##account_search",
		Tr("accounts.search.placeholder", "Search accounts...").c_str(),
		m_searchBuffer.data(),
		m_searchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##search_accounts", Tr("common.search", "Search")).c_str()) || submitSearch)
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
	if (ImGui::Button(std::format("{}##refresh_accounts", Tr("common.refresh", "Refresh")).c_str()))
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
	if (ImGui::BeginTable("AccountsTable", 6, tableFlags, ImVec2(0.0f, -footerHeight)))
	{
		ImGui::TableSetupColumn(Tr("accounts.field.name1", "Name 1").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.24f);
		ImGui::TableSetupColumn(Tr("accounts.field.name2", "Name 2").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.19f);
		ImGui::TableSetupColumn(Tr("accounts.field.name3", "Name 3").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.18f);
		ImGui::TableSetupColumn(Tr("accounts.field.type", "Account Type").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.19f);
		ImGui::TableSetupColumn(Tr("accounts.field.updated_on", "Updated On").c_str(), ImGuiTableColumnFlags_WidthFixed, 130.0f);
		ImGui::TableSetupColumn(Tr("common.actions", "Actions").c_str(), ImGuiTableColumnFlags_WidthFixed, 180.0f);
		ImGui::TableHeadersRow();

		for (const auto& account : m_accounts)
		{
			ImGui::TableNextRow();
			ImGui::PushID(account.guid.c_str());

			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(account.name1.c_str());

			ImGui::TableSetColumnIndex(1);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(account.name2.empty() ? "-" : account.name2.c_str());
			}

			ImGui::TableSetColumnIndex(2);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(account.name3.empty() ? "-" : account.name3.c_str());
			}

			ImGui::TableSetColumnIndex(3);
			{
				const std::string typeDisplay = FormatAccountTypeDisplay(
					account.account_type_code,
					account.account_type_label
				);
				ImGui::TextUnformatted(typeDisplay.empty() ? "-" : typeDisplay.c_str());
			}

			ImGui::TableSetColumnIndex(4);
			{
				auto style = theme.GetStyle("text.muted");
				const std::string updatedStr = FormatTimestamp(account.updated_on);
				ImGui::TextUnformatted(updatedStr.c_str());
			}

			ImGui::TableSetColumnIndex(5);
			if (ImGui::SmallButton(Tr("common.view", "View").c_str()))
			{
				TB_CREATE_PUSH_VIEW_EVENT_CMD(
					GetContext()->eventDispatcher,
					AccountsView,
					std::make_unique<tb::ui::AccountViewData>(tb::ui::AccountViewMode::View, account.guid)
				);
			}

			ImGui::SameLine();
			if (auto style = theme.GetStyle("buttons.secondary");
				ImGui::SmallButton(Tr("common.edit", "Edit").c_str()))
			{
				TB_CREATE_PUSH_VIEW_EVENT_CMD(
					GetContext()->eventDispatcher,
					AccountsView,
					std::make_unique<tb::ui::AccountViewData>(tb::ui::AccountViewMode::Edit, account.guid)
				);
			}

			ImGui::SameLine();
			if (auto style = theme.GetStyle("buttons.danger");
				ImGui::SmallButton(Tr("common.delete", "Delete").c_str()))
			{
				m_pendingDeleteGuid = account.guid;
				m_pendingDeleteName = account.name1;
				m_openDeletePopup = true;
				m_closeDeletePopup = false;
			}

			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	if (m_openDeletePopup)
	{
		ImGui::OpenPopup("##ConfirmDeleteAccountModal");
		m_openDeletePopup = false;
	}

	if (ImGui::BeginPopupModal("##ConfirmDeleteAccountModal", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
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
				Tr("accounts.delete.confirm_prompt", "Are you sure you want to delete"),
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
			store.DeleteAccount(
				targetGuid,
				[this, alive = m_alive](const tb::ui::AccountStore::DeleteAccountResult& result) {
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
						if (m_accounts.size() == 1 && m_currentPage > 0)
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
		: (m_accounts.size() == m_pageSize)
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
					Tr("accounts.total_suffix", "total")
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

void AccountsView::RenderViewMode()
{
	const auto& theme = GetContext()->themeManager;

	if (m_isLoadingAccount)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	if (!m_account.has_value())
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

	const auto& account = *m_account;

	if (ImGui::BeginChild("##ViewDetailsRegion", ImVec2(0.0f, -footerHeight)))
	{
		const ImGuiTableFlags detailTableFlags =
			ImGuiTableFlags_BordersInnerH |
			ImGuiTableFlags_PadOuterX |
			ImGuiTableFlags_SizingFixedFit;

		if (ImGui::BeginTable("##AccountViewTable", 2, detailTableFlags))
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

			renderRow(Tr("accounts.field.name1", "Name 1"), account.name1);
			renderRow(Tr("accounts.field.name2", "Name 2"), account.name2);
			renderRow(Tr("accounts.field.name3", "Name 3"), account.name3);
			renderRow(
				Tr("accounts.field.type", "Account Type"),
				FormatAccountTypeDisplay(account.account_type_code, account.account_type_label)
			);
			renderRow(Tr("accounts.field.book", "Book"), account.book_name);
			renderRow(Tr("accounts.field.created_on", "Created On"), FormatTimestamp(account.created_on));
			renderRow(Tr("accounts.field.updated_on", "Updated On"), FormatTimestamp(account.updated_on));

			ImGui::EndTable();
		}
	}
	ImGui::EndChild();

	ImGui::Separator();
	ImGui::Spacing();

	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##switch_to_edit", Tr("common.edit", "Edit")).c_str(), buttonSize))
	{
		if (auto* accountData = GetData<tb::ui::AccountViewData>())
		{
			m_errorMessage.clear();
			PopulateFormFromAccount(account);
			m_openedFromView = true;
			accountData->view_mode = tb::ui::AccountViewMode::Edit;
		}
	}

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##close_view", Tr("common.close", "Close")).c_str(), buttonSize))
	{
		Close();
	}
}

void AccountsView::RenderEditMode()
{
	const auto& theme = GetContext()->themeManager;

	if (m_isLoadingAccount)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	if (!m_account.has_value())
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

	RenderAccountForm(true);
}

void AccountsView::RenderCreateMode()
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
				Tr("accounts.warning.no_active_book", "Please open a book first to manage its accounts.").c_str()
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

	RenderAccountForm(false);
}

void AccountsView::RenderAccountForm(bool is_edit_mode)
{
	const auto& theme = GetContext()->themeManager;
	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	ImGui::BeginDisabled(m_isSubmitting);

	if (ImGui::BeginChild("##AccountFormRegion", ImVec2(0.0f, -footerHeight)))
	{
		if (ImGui::BeginTable("##AccountFormTable", 2, ImGuiTableFlags_PadOuterX | ImGuiTableFlags_SizingFixedFit))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 130.0f);
			ImGui::TableSetupColumn("Input", ImGuiTableColumnFlags_WidthStretch);

			// Name 1 (required)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("accounts.field.name1", "Name 1").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##account_name1", m_name1Buffer.data(), m_name1Buffer.size());

			// Name 2 (optional)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("accounts.field.name2", "Name 2").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##account_name2", m_name2Buffer.data(), m_name2Buffer.size());

			// Name 3 (optional)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("accounts.field.name3", "Name 3").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##account_name3", m_name3Buffer.data(), m_name3Buffer.size());

			// Account Type (required combo box)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("accounts.field.type", "Account Type").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			{
				std::string typePreview = Tr("accounts.placeholder.select_type", "Select account type...");
				for (const auto& accountType : m_accountTypes)
				{
					if (accountType.guid == m_selectedAccountTypeGuid)
					{
						typePreview = FormatAccountTypeDisplay(accountType);
						break;
					}
				}

				if (ImGui::BeginCombo("##account_type", typePreview.c_str()))
				{
					for (const auto& accountType : m_accountTypes)
					{
						const bool isSelected = (accountType.guid == m_selectedAccountTypeGuid);
						const std::string itemLabel = std::format(
							"{}##{}",
							FormatAccountTypeDisplay(accountType),
							accountType.guid
						);
						if (ImGui::Selectable(itemLabel.c_str(), isSelected))
						{
							m_selectedAccountTypeGuid = accountType.guid;
						}
						if (isSelected)
						{
							ImGui::SetItemDefaultFocus();
						}
					}
					ImGui::EndCombo();
				}
			}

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
		ImGui::Button(std::format("{}##save_account", Tr("common.save", "Save")).c_str(), buttonSize))
	{
		const std::string trimmedName1 = TrimWhitespace(m_name1Buffer.data());
		const std::string trimmedName2 = TrimWhitespace(m_name2Buffer.data());
		const std::string trimmedName3 = TrimWhitespace(m_name3Buffer.data());

		if (trimmedName1.empty())
		{
			m_errorMessage = Tr("accounts.validation.name1_required", "Account primary name (Name 1) is required.");
		}
		else if (m_selectedAccountTypeGuid.empty())
		{
			m_errorMessage = Tr("accounts.validation.type_required", "Account type is required.");
		}
		else
		{
			m_errorMessage.clear();
			m_isSubmitting = true;

			if (is_edit_mode && m_account.has_value())
			{
				tb::dto::UpdateAccountCommand cmd{
					.guid = m_account->guid,
					.name1 = trimmedName1,
					.name2 = trimmedName2,
					.name3 = trimmedName3,
					.account_type_guid = m_selectedAccountTypeGuid
				};

				GetAccountStore().UpdateAccount(
					cmd,
					[this, alive = m_alive](const tb::ui::AccountStore::AccountResult& result) {
						if (!*alive)
						{
							return;
						}
						OnAccountEdit(result);
					}
				);
			}
			else
			{
				tb::dto::CreateAccountCommand cmd{
					.name1 = trimmedName1,
					.name2 = trimmedName2,
					.name3 = trimmedName3,
					.account_type_guid = m_selectedAccountTypeGuid
				};

				GetAccountStore().CreateAccount(
					cmd,
					[this, alive = m_alive](const tb::ui::AccountStore::AccountResult& result) {
						if (!*alive)
						{
							return;
						}
						OnAccountCreate(result);
					}
				);
			}
		}
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##cancel_account", Tr("common.cancel", "Cancel")).c_str(), buttonSize))
	{
		m_errorMessage.clear();
		if (is_edit_mode && m_openedFromView)
		{
			m_openedFromView = false;
			if (auto* accountData = GetData<tb::ui::AccountViewData>())
			{
				accountData->view_mode = tb::ui::AccountViewMode::View;
			}
		}
		else
		{
			Close();
		}
	}

	ImGui::EndDisabled();
}

void AccountsView::FetchPage(std::uint32_t page, bool force_refresh)
{
	m_hasFetchedInitialPage = true;
	m_isLoadingList = true;
	m_currentPage = page;

	tb::dto::QueryAccountCommand filter{};
	filter.search_term = m_activeSearchTerm;

	GetAccountStore().GetPage(
		page,
		m_pageSize,
		[this, alive = m_alive, requestedPage = page](const tb::ui::AccountStore::AccountListResult& result) {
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
			m_accounts = result.data;

			auto& store = GetAccountStore();
			m_hadTotalCount = store.HasTotalCount();
			m_lastKnownTotalCount = store.GetTotalCount();
		},
		filter,
		force_refresh
	);
}

void AccountsView::LoadAccountForDetail(const std::string& guid)
{
	m_accountLoadRequested = true;
	m_isLoadingAccount = true;

	GetAccountStore().GetAccount(
		guid,
		[this, alive = m_alive](const tb::ui::AccountStore::AccountResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingAccount = false;
			if (result.error)
			{
				m_errorMessage = result.error_message;
				return;
			}

			m_errorMessage.clear();
			m_account = result.data;
			PopulateFormFromAccount(*m_account);
		}
	);
}

void AccountsView::LoadFormLookups()
{
	m_lookupsLoaded = true;

	GetAccountTypeStore().GetPage(
		0,
		200,
		[this, alive = m_alive](const tb::ui::AccountTypeStore::AccountTypeListResult& result) {
			if (!*alive || result.error)
			{
				return;
			}

			m_accountTypes = result.data;
			if (m_selectedAccountTypeGuid.empty() && !m_accountTypes.empty())
			{
				m_selectedAccountTypeGuid = m_accountTypes.front().guid;
			}
		}
	);
}

void AccountsView::PopulateFormFromAccount(const tb::dto::Account& account)
{
	CopyToBuffer(account.name1, m_name1Buffer);
	CopyToBuffer(account.name2, m_name2Buffer);
	CopyToBuffer(account.name3, m_name3Buffer);
	m_selectedAccountTypeGuid = account.account_type_guid;
}

void AccountsView::ResetFormForCreate()
{
	m_name1Buffer[0] = '\0';
	m_name2Buffer[0] = '\0';
	m_name3Buffer[0] = '\0';
	m_selectedAccountTypeGuid.clear();
	m_errorMessage.clear();
}

void AccountsView::OnAccountCreate(const tb::ui::AccountStore::AccountResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	Close();
}

void AccountsView::OnAccountEdit(const tb::ui::AccountStore::AccountResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	m_errorMessage.clear();
	m_account = result.data;

	if (m_openedFromView)
	{
		m_openedFromView = false;
		if (auto* accountData = GetData<tb::ui::AccountViewData>())
		{
			accountData->view_mode = tb::ui::AccountViewMode::View;
		}
	}
	else
	{
		Close();
	}
}

tb::ui::BookStore& AccountsView::GetBookStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::BookStore>();
}

tb::ui::AccountStore& AccountsView::GetAccountStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::AccountStore>();
}

tb::ui::AccountTypeStore& AccountsView::GetAccountTypeStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::AccountTypeStore>();
}

std::string AccountsView::Tr(std::string_view key, std::string_view fallback) const
{
	if (GetContext() && GetContext()->i18n.HasKey(key))
	{
		return GetContext()->i18n.GetText(key);
	}
	return std::string(fallback);
}

} // ns tb::ui