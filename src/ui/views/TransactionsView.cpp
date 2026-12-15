#include "events/PushView.hpp"
#include "ui/views/TransactionsView.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <chrono>
#include <cmath>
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

template<typename ThreePartEntity>
std::string FormatThreePartDisplayName(const ThreePartEntity& entity)
{
	std::string full = entity.name1;
	if (!entity.name2.empty())
	{
		if (!full.empty()) full += ' ';
		full += entity.name2;
	}
	if (!entity.name3.empty())
	{
		if (!full.empty()) full += ' ';
		full += entity.name3;
	}
	return full;
}

std::string FormatAccountWithType(const tb::dto::Account& account)
{
	std::string name = FormatThreePartDisplayName(account);
	if (!account.account_type_label.empty())
	{
		name = std::format("{} [{}]", name, account.account_type_label);
	}
	return name;
}

std::string FormatCurrencyDisplay(const tb::dto::Currency& currency)
{
	if (!currency.label.empty())
	{
		return std::format("{} ({}) - {}", currency.code, currency.symbol, currency.label);
	}
	return std::format("{} ({})", currency.code, currency.symbol);
}

double ComputeGrossTransactionAmount(const tb::dto::Transaction& transaction) noexcept
{
	double positiveTotal = 0.0;
	for (const auto& item : transaction.items)
	{
		if (item.amount > 0.0)
		{
			positiveTotal += item.amount;
		}
	}
	return positiveTotal;
}

std::string BuildLegsSummary(const tb::dto::Transaction& transaction)
{
	if (transaction.items.empty())
	{
		return "-";
	}

	if (transaction.items.size() == 2)
	{
		const auto& first = transaction.items[0];
		const auto& second = transaction.items[1];
		if (first.partner_name == second.partner_name && !first.partner_name.empty())
		{
			return std::format("{} <-> {} ({})", first.account_name, second.account_name, first.partner_name);
		}
		return std::format("{} <-> {}", first.account_name, second.account_name);
	}

	return std::format("{} ({} items)", transaction.items.front().account_name, transaction.items.size());
}

} // ns

namespace tb::ui
{

TransactionsView::TransactionsView(
	std::unique_ptr<tb::ui::ViewContext> context,
	std::unique_ptr<tb::ui::ViewData> data
)
	: GenericView(std::move(context), std::move(data))
{
}

TransactionsView::~TransactionsView()
{
	*m_alive = false;
}

void TransactionsView::Update()
{
	auto* trxData = GetData<tb::ui::TransactionViewData>();
	if (!trxData)
	{
		return;
	}

	const auto& activeBook = GetBookStore().GetActiveBook();
	const std::string currentBookGuid = activeBook.has_value() ? activeBook->guid : std::string{};

	if (trxData->view_mode == tb::ui::TransactionViewMode::List)
	{
		if (!activeBook.has_value())
		{
			m_loadedBookGuid.clear();
			m_transactions.clear();
			m_expandedGuids.clear();
			m_hasFetchedInitialPage = false;
			return;
		}

		if (currentBookGuid != m_loadedBookGuid)
		{
			m_loadedBookGuid = currentBookGuid;
			m_currentPage = 0;
			m_expandedGuids.clear();
			m_filterAccountGuid.clear();
			m_filterAccountName.clear();
			m_filterPartnerGuid.clear();
			m_filterPartnerName.clear();
			m_filterProductGuid.clear();
			m_filterProductName.clear();
			m_hasFetchedInitialPage = false;
			m_lookupsLoaded = false;
		}

		if (!m_lookupsLoaded)
		{
			LoadFormLookups();
		}

		if (!m_hasFetchedInitialPage && !m_isLoadingList)
		{
			FetchTransactionsPage(0);
			return;
		}

		// Reload when another TransactionsView mutates or invalidates TransactionStore's cache.
		auto& store = GetTransactionStore();
		const bool hasTotalCount = store.HasTotalCount();
		const std::uint64_t totalCount = store.GetTotalCount();
		if (!m_isLoadingList && (hasTotalCount != m_hadTotalCount || (hasTotalCount && totalCount != m_lastKnownTotalCount)))
		{
			FetchTransactionsPage(m_currentPage);
		}
	}
	else if (trxData->view_mode == tb::ui::TransactionViewMode::Create)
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
	else if (trxData->view_mode == tb::ui::TransactionViewMode::View || trxData->view_mode == tb::ui::TransactionViewMode::Edit)
	{
		if (!m_transactionLoadRequested && !m_transaction.has_value())
		{
			m_loadedBookGuid = currentBookGuid;
			if (trxData->transaction_guid.has_value() && !trxData->transaction_guid->empty())
			{
				LoadTransactionForDetail(*trxData->transaction_guid);
			}
			else
			{
				m_transactionLoadRequested = true;
				m_errorMessage = Tr("transactions.error.missing_id", "Missing transaction identifier.");
			}
		}

		if (trxData->view_mode == tb::ui::TransactionViewMode::Edit && activeBook.has_value() && !m_lookupsLoaded)
		{
			LoadFormLookups();
		}
	}
}

tb::ui::LayerType TransactionsView::GetLayerType()
{
	return tb::ui::LayerType::User;
}

void TransactionsView::Render()
{
	auto* trxData = GetData<tb::ui::TransactionViewData>();
	if (!trxData)
	{
		TB_LOG_CORE_CRT("Transaction data is null. Render is cancelled.");
		Close();
		return;
	}

	std::string visibleTitle;
	ImVec2 initialSize(780.0f, 580.0f);
	ImVec2 minSize(520.0f, 360.0f);

	switch (trxData->view_mode)
	{
	case tb::ui::TransactionViewMode::List:
	visibleTitle = Tr("transactions.window.list", "Transactions");
	initialSize = ImVec2(1200.0f, 620.0f);
	minSize = ImVec2(880.0f, 380.0f);
	break;
	case tb::ui::TransactionViewMode::View:
	visibleTitle = m_transaction.has_value()
		? std::format("{} - {}", Tr("transactions.window.view", "Transaction Details"), m_transaction->description)
		: Tr("transactions.window.view", "Transaction Details");
	initialSize = ImVec2(820.0f, 540.0f);
	break;
	case tb::ui::TransactionViewMode::Edit:
	visibleTitle = m_transaction.has_value()
		? std::format("{} - {}", Tr("transactions.window.edit", "Edit Transaction"), m_transaction->description)
		: Tr("transactions.window.edit", "Edit Transaction");
	initialSize = ImVec2(980.0f, 640.0f);
	minSize = ImVec2(760.0f, 440.0f);
	break;
	case tb::ui::TransactionViewMode::Create:
	visibleTitle = Tr("transactions.window.create", "Create Transaction");
	initialSize = ImVec2(980.0f, 640.0f);
	minSize = ImVec2(760.0f, 440.0f);
	break;
	}

	// Suffix with the instance view GUID so multiple open windows never collide
	// and in-place View <-> Edit switches preserve window geometry and state.
	const std::string windowTitle = std::format("{}###TransactionsView_{}", visibleTitle, GetViewGuid());

	ImGui::SetNextWindowSize(initialSize, ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(minSize, ImVec2(FLT_MAX, FLT_MAX));

	bool open = !ShouldClose();
	if (ImGui::Begin(windowTitle.c_str(), &open))
	{
		switch (trxData->view_mode)
		{
		case tb::ui::TransactionViewMode::Create:
		RenderCreateMode();
		break;
		case tb::ui::TransactionViewMode::Edit:
		RenderEditMode();
		break;
		case tb::ui::TransactionViewMode::View:
		RenderViewMode();
		break;
		case tb::ui::TransactionViewMode::List:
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

void TransactionsView::RenderListMode()
{
	auto& store = GetTransactionStore();
	const auto& theme = GetContext()->themeManager;

	if (!GetBookStore().HasActiveBook())
	{
		auto style = theme.GetStyle("text.muted");
		ImGui::TextWrapped(
			"%s",
			Tr("transactions.warning.no_active_book", "Please open a book first to manage its transactions.").c_str()
		);
		return;
	}

	if (auto style = theme.GetStyle("buttons.primary");
		ImGui::Button(std::format("{}##create_transaction", Tr("transactions.action.create", "Create")).c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			TransactionsView,
			std::make_unique<tb::ui::TransactionViewData>(tb::ui::TransactionViewMode::Create)
		);
	}

	ImGui::SameLine();
	ImGui::SetNextItemWidth(220.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##transaction_search",
		Tr("transactions.search.placeholder", "Search description or notes...").c_str(),
		m_searchBuffer.data(),
		m_searchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##search_transactions", Tr("common.search", "Search")).c_str()) || submitSearch)
	{
		m_activeSearchTerm = TrimWhitespace(m_searchBuffer.data());
		m_activePostedFrom = TrimWhitespace(m_filterPostedFromBuffer.data());
		m_activePostedTo = TrimWhitespace(m_filterPostedToBuffer.data());
		FetchTransactionsPage(0);
	}

	const bool hasAnyFilter =
		!m_activeSearchTerm.empty() ||
		m_searchBuffer[0] != '\0' ||
		!m_filterCurrencyGuid.empty() ||
		!m_filterAccountGuid.empty() ||
		!m_filterPartnerGuid.empty() ||
		!m_filterProductGuid.empty() ||
		!m_activePostedFrom.empty() ||
		!m_activePostedTo.empty() ||
		m_useMinAmountFilter ||
		m_useMaxAmountFilter;

	if (hasAnyFilter)
	{
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("{}##clear_transaction_filters", Tr("common.clear", "Clear")).c_str()))
		{
			m_searchBuffer[0] = '\0';
			m_activeSearchTerm.clear();
			m_filterCurrencyGuid.clear();
			m_filterAccountGuid.clear();
			m_filterAccountName.clear();
			m_filterPartnerGuid.clear();
			m_filterPartnerName.clear();
			m_filterProductGuid.clear();
			m_filterProductName.clear();
			m_filterPostedFromBuffer[0] = '\0';
			m_filterPostedToBuffer[0] = '\0';
			m_activePostedFrom.clear();
			m_activePostedTo.clear();
			m_useMinAmountFilter = false;
			m_useMaxAmountFilter = false;
			m_filterMinAmount = 0.0;
			m_filterMaxAmount = 0.0;
			FetchTransactionsPage(0);
		}
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##toggle_filters", Tr("common.filters", "Filters")).c_str()))
	{
		m_showAdvancedFilters = !m_showAdvancedFilters;
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(m_isLoadingList);
	if (ImGui::Button(std::format("{}##refresh_transactions", Tr("common.refresh", "Refresh")).c_str()))
	{
		FetchTransactionsPage(m_currentPage, true);
	}
	ImGui::EndDisabled();

	if (m_showAdvancedFilters)
	{
		ImGui::Separator();

		// Row 1: Account, Partner, Product pickers
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Tr("transactions.filter.account", "Account:").c_str());
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(
				std::format("{}##filter_account_btn", m_filterAccountGuid.empty() ? Tr("common.any", "Any") : m_filterAccountName).c_str()
			))
		{
			OpenAccountPicker(PickerTarget::FilterAccount);
		}
		if (!m_filterAccountGuid.empty())
		{
			ImGui::SameLine();
			if (ImGui::SmallButton("x##clear_filter_account"))
			{
				m_filterAccountGuid.clear();
				m_filterAccountName.clear();
				FetchTransactionsPage(0);
			}
		}

		ImGui::SameLine();
		ImGui::TextUnformatted(Tr("transactions.filter.partner", "Partner:").c_str());
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(
				std::format("{}##filter_partner_btn", m_filterPartnerGuid.empty() ? Tr("common.any", "Any") : m_filterPartnerName).c_str()
			))
		{
			OpenPartnerPicker(PickerTarget::FilterPartner);
		}
		if (!m_filterPartnerGuid.empty())
		{
			ImGui::SameLine();
			if (ImGui::SmallButton("x##clear_filter_partner"))
			{
				m_filterPartnerGuid.clear();
				m_filterPartnerName.clear();
				FetchTransactionsPage(0);
			}
		}

		ImGui::SameLine();
		ImGui::TextUnformatted(Tr("transactions.filter.product", "Product:").c_str());
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(
				std::format("{}##filter_product_btn", m_filterProductGuid.empty() ? Tr("common.any", "Any") : m_filterProductName).c_str()
			))
		{
			OpenProductPicker(PickerTarget::FilterProduct);
		}
		if (!m_filterProductGuid.empty())
		{
			ImGui::SameLine();
			if (ImGui::SmallButton("x##clear_filter_product"))
			{
				m_filterProductGuid.clear();
				m_filterProductName.clear();
				FetchTransactionsPage(0);
			}
		}

		// Row 2: Currency, Posted Date Range, Amount Range
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Tr("transactions.filter.currency", "Currency:").c_str());
		ImGui::SameLine();
		ImGui::SetNextItemWidth(140.0f);
		{
			std::string currencyPreview = Tr("common.any", "Any");
			for (const auto& c : m_currencies)
			{
				if (c.guid == m_filterCurrencyGuid)
				{
					currencyPreview = std::format("{} ({})", c.code, c.symbol);
					break;
				}
			}
			if (ImGui::BeginCombo("##filter_currency", currencyPreview.c_str()))
			{
				if (ImGui::Selectable(Tr("common.any", "Any").c_str(), m_filterCurrencyGuid.empty()))
				{
					m_filterCurrencyGuid.clear();
					FetchTransactionsPage(0);
				}
				for (const auto& c : m_currencies)
				{
					const bool selected = (c.guid == m_filterCurrencyGuid);
					const std::string label = std::format("{} ({})##{}", c.code, c.symbol, c.guid);
					if (ImGui::Selectable(label.c_str(), selected))
					{
						m_filterCurrencyGuid = c.guid;
						FetchTransactionsPage(0);
					}
				}
				ImGui::EndCombo();
			}
		}

		ImGui::SameLine();
		ImGui::TextUnformatted(Tr("transactions.filter.from", "From:").c_str());
		ImGui::SameLine();
		ImGui::SetNextItemWidth(105.0f);
		if (ImGui::InputTextWithHint("##filter_date_from", "YYYY-MM-DD", m_filterPostedFromBuffer.data(), m_filterPostedFromBuffer.size(), ImGuiInputTextFlags_EnterReturnsTrue))
		{
			m_activePostedFrom = TrimWhitespace(m_filterPostedFromBuffer.data());
			FetchTransactionsPage(0);
		}

		ImGui::SameLine();
		ImGui::TextUnformatted(Tr("transactions.filter.to", "To:").c_str());
		ImGui::SameLine();
		ImGui::SetNextItemWidth(105.0f);
		if (ImGui::InputTextWithHint("##filter_date_to", "YYYY-MM-DD", m_filterPostedToBuffer.data(), m_filterPostedToBuffer.size(), ImGuiInputTextFlags_EnterReturnsTrue))
		{
			m_activePostedTo = TrimWhitespace(m_filterPostedToBuffer.data());
			FetchTransactionsPage(0);
		}

		ImGui::SameLine();
		if (ImGui::Checkbox(Tr("transactions.filter.min_amt", "Min:").c_str(), &m_useMinAmountFilter))
		{
			FetchTransactionsPage(0);
		}
		if (m_useMinAmountFilter)
		{
			ImGui::SameLine();
			ImGui::SetNextItemWidth(90.0f);
			if (ImGui::InputDouble("##filter_min_amount", &m_filterMinAmount, 0.0, 0.0, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue))
			{
				FetchTransactionsPage(0);
			}
		}

		ImGui::SameLine();
		if (ImGui::Checkbox(Tr("transactions.filter.max_amt", "Max:").c_str(), &m_useMaxAmountFilter))
		{
			FetchTransactionsPage(0);
		}
		if (m_useMaxAmountFilter)
		{
			ImGui::SameLine();
			ImGui::SetNextItemWidth(90.0f);
			if (ImGui::InputDouble("##filter_max_amount", &m_filterMaxAmount, 0.0, 0.0, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue))
			{
				FetchTransactionsPage(0);
			}
		}
	}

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
	if (ImGui::BeginTable("TransactionsTable", 6, tableFlags, ImVec2(0.0f, -footerHeight)))
	{
		ImGui::TableSetupColumn(Tr("transactions.field.posted_date", "Posted Date").c_str(), ImGuiTableColumnFlags_WidthFixed, 125.0f);
		ImGui::TableSetupColumn(Tr("transactions.field.description", "Description").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.28f);
		ImGui::TableSetupColumn(Tr("transactions.field.accounts", "Accounts / Partner").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.34f);
		ImGui::TableSetupColumn(Tr("transactions.field.currency", "Currency").c_str(), ImGuiTableColumnFlags_WidthFixed, 75.0f);
		ImGui::TableSetupColumn(Tr("transactions.field.amount", "Amount").c_str(), ImGuiTableColumnFlags_WidthFixed, 115.0f);
		ImGui::TableSetupColumn(Tr("common.actions", "Actions").c_str(), ImGuiTableColumnFlags_WidthFixed, 180.0f);
		ImGui::TableHeadersRow();

		for (const auto& transaction : m_transactions)
		{
			RenderTransactionRow(transaction);
		}

		ImGui::EndTable();
	}

	if (m_openAccountPopup)
	{
		ImGui::OpenPopup("##SelectAccountModal");
		m_openAccountPopup = false;
	}
	RenderAccountPickerModal();

	if (m_openPartnerPopup)
	{
		ImGui::OpenPopup("##SelectPartnerModal");
		m_openPartnerPopup = false;
	}
	RenderPartnerPickerModal();

	if (m_openProductPopup)
	{
		ImGui::OpenPopup("##SelectProductModal");
		m_openProductPopup = false;
	}
	RenderProductPickerModal();

	if (m_openDeletePopup)
	{
		ImGui::OpenPopup("##ConfirmDeleteTransactionModal");
		m_openDeletePopup = false;
	}

	if (ImGui::BeginPopupModal("##ConfirmDeleteTransactionModal", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		if (m_closeDeletePopup)
		{
			m_closeDeletePopup = false;
			m_pendingDeleteGuid.clear();
			m_pendingDeleteDescription.clear();
			ImGui::CloseCurrentPopup();
		}

		ImGui::Text(
			"%s",
			std::format(
				"{} \"{}\"?",
				Tr("transactions.delete.confirm_prompt", "Are you sure you want to delete"),
				m_pendingDeleteDescription
			).c_str()
		);
		ImGui::Spacing();

		ImGui::BeginDisabled(m_isDeleting);
		if (auto style = theme.GetStyle(m_isDeleting ? "buttons.danger.disabled" : "buttons.danger");
			ImGui::Button(std::format("{}##confirm_delete", Tr("common.delete", "Delete")).c_str()))
		{
			m_isDeleting = true;
			const std::string targetGuid = m_pendingDeleteGuid;
			store.DeleteTransaction(
				targetGuid,
				[this, alive = m_alive](const tb::ui::TransactionStore::DeleteTransactionResult& result) {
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
						FetchTransactionsPage(m_currentPage, true);
					}
				}
			);
		}

		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("{}##cancel_delete", Tr("common.cancel", "Cancel")).c_str()))
		{
			m_pendingDeleteGuid.clear();
			m_pendingDeleteDescription.clear();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();

		ImGui::EndPopup();
	}

	// Pagination footer
	ImGui::Separator();
	const std::uint32_t totalPages = std::max<std::uint32_t>(1, store.GetTotalPages(m_pageSize));
	const bool canGoPrev = !m_isLoadingList && m_currentPage > 0;
	const bool canGoNext = !m_isLoadingList && ((m_currentPage + 1) < totalPages);

	ImGui::BeginDisabled(!canGoPrev);
	if (ImGui::Button(std::format("{}##prev_page", Tr("common.previous", "Previous")).c_str()))
	{
		FetchTransactionsPage(m_currentPage - 1);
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
				store.GetTotalCount(),
				Tr("transactions.total_suffix", "total")
			).c_str()
		);
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(!canGoNext);
	if (ImGui::Button(std::format("{}##next_page", Tr("common.next", "Next")).c_str()))
	{
		FetchTransactionsPage(m_currentPage + 1);
	}
	ImGui::EndDisabled();

	if (m_isLoadingList)
	{
		ImGui::SameLine();
		auto style = theme.GetStyle("text.muted");
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
	}
}

void TransactionsView::RenderTransactionRow(const tb::dto::Transaction& transaction)
{
	const auto& theme = GetContext()->themeManager;
	const bool hasItems = !transaction.items.empty();
	bool isExpanded = hasItems && m_expandedGuids.contains(transaction.guid);
	const std::string postedStr = FormatDate(transaction.posted_date);
	const std::string currencyTag = !transaction.currency_symbol.empty() ? transaction.currency_symbol : transaction.currency_code;

	ImGui::TableNextRow();
	ImGui::PushID(transaction.guid.c_str());

	// Column 0: Posted Date with disclosure toggle for inline item lines
	ImGui::TableSetColumnIndex(0);
	if (hasItems)
	{
		ImGui::SetNextItemOpen(isExpanded, ImGuiCond_Always);
		ImGui::TreeNodeEx(
			"##trx_node",
			ImGuiTreeNodeFlags_NoTreePushOnOpen,
			"%s",
			postedStr.c_str()
		);
		if (ImGui::IsItemToggledOpen())
		{
			isExpanded = !isExpanded;
			if (isExpanded)
			{
				m_expandedGuids.insert(transaction.guid);
			}
			else
			{
				m_expandedGuids.erase(transaction.guid);
			}
		}
	}
	else
	{
		ImGui::TreeNodeEx(
			"##trx_leaf",
			ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen,
			"%s",
			postedStr.c_str()
		);
	}

	// Column 1: Description
	ImGui::TableSetColumnIndex(1);
	ImGui::TextUnformatted(transaction.description.c_str());

	// Column 2: Accounts / Partner summary
	ImGui::TableSetColumnIndex(2);
	{
		auto style = theme.GetStyle("text.muted");
		const std::string summary = BuildLegsSummary(transaction);
		ImGui::TextUnformatted(summary.c_str());
	}

	// Column 3: Currency
	ImGui::TableSetColumnIndex(3);
	{
		auto style = theme.GetStyle("text.muted");
		ImGui::TextUnformatted(transaction.currency_code.c_str());
	}

	// Column 4: Gross Amount
	ImGui::TableSetColumnIndex(4);
	{
		const double grossAmount = ComputeGrossTransactionAmount(transaction);
		ImGui::TextUnformatted(std::format("{:.2f} {}", grossAmount, currencyTag).c_str());
	}

	// Column 5: Actions
	ImGui::TableSetColumnIndex(5);
	if (ImGui::SmallButton(Tr("common.view", "View").c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			TransactionsView,
			std::make_unique<tb::ui::TransactionViewData>(tb::ui::TransactionViewMode::View, transaction.guid)
		);
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::SmallButton(Tr("common.edit", "Edit").c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			TransactionsView,
			std::make_unique<tb::ui::TransactionViewData>(tb::ui::TransactionViewMode::Edit, transaction.guid)
		);
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.danger");
		ImGui::SmallButton(Tr("common.delete", "Delete").c_str()))
	{
		m_pendingDeleteGuid = transaction.guid;
		m_pendingDeleteDescription = transaction.description;
		m_openDeletePopup = true;
		m_closeDeletePopup = false;
	}

	ImGui::PopID();

	// Expanded inline item breakdown
	if (hasItems && isExpanded)
	{
		for (const auto& item : transaction.items)
		{
			ImGui::TableNextRow();
			ImGui::PushID(item.guid.c_str());

			ImGui::TableSetColumnIndex(0);
			ImGui::Indent(18.0f);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::Text("#%d", item.line_number);
			}
			ImGui::Unindent(18.0f);

			ImGui::TableSetColumnIndex(1);
			{
				auto style = theme.GetStyle("text.muted");
				std::string lineMemo = item.memo.empty() ? "-" : item.memo;
				if (!item.product_name.empty())
				{
					lineMemo = std::format("[{}] {}", item.product_name, lineMemo);
				}
				ImGui::TextUnformatted(lineMemo.c_str());
			}

			ImGui::TableSetColumnIndex(2);
			{
				auto style = theme.GetStyle("text.muted");
				const std::string legLabel = item.partner_name.empty()
					? item.account_name
					: std::format("{} ({})", item.account_name, item.partner_name);
				ImGui::TextUnformatted(legLabel.c_str());
			}

			ImGui::TableSetColumnIndex(3);
			{
				auto style = theme.GetStyle("text.muted");
				if (item.quantity != 0.0)
				{
					ImGui::Text("x%.2f", item.quantity);
				}
				else
				{
					ImGui::TextUnformatted("-");
				}
			}

			ImGui::TableSetColumnIndex(4);
			{
				auto style = theme.GetStyle(item.amount < 0.0 ? "colors.danger" : "text.muted");
				ImGui::TextUnformatted(std::format("{:+.2f} {}", item.amount, currencyTag).c_str());
			}

			ImGui::PopID();
		}
	}
}

void TransactionsView::RenderViewMode()
{
	const auto& theme = GetContext()->themeManager;

	if (m_isLoadingTransaction)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	if (!m_transaction.has_value())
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

	const auto& trx = *m_transaction;
	const std::string currencyTag = !trx.currency_symbol.empty() ? trx.currency_symbol : trx.currency_code;

	if (ImGui::BeginChild("##ViewDetailsRegion", ImVec2(0.0f, -footerHeight)))
	{
		const ImGuiTableFlags detailTableFlags =
			ImGuiTableFlags_BordersInnerH |
			ImGuiTableFlags_PadOuterX |
			ImGuiTableFlags_SizingFixedFit;

		if (ImGui::BeginTable("##TransactionViewTable", 2, detailTableFlags))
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

			renderRow(Tr("transactions.field.description", "Description"), trx.description);
			renderRow(Tr("transactions.field.book", "Book"), trx.book_name);
			renderRow(Tr("transactions.field.posted_date", "Posted Date"), FormatDate(trx.posted_date));
			renderRow(Tr("transactions.field.recorded_at", "Recorded At"), FormatTimestamp(trx.recorded_at));
			renderRow(
				Tr("transactions.field.currency", "Currency"),
				std::format("{} ({})", trx.currency_code, trx.currency_symbol)
			);
			renderRow(Tr("transactions.field.created_on", "Created On"), FormatTimestamp(trx.created_on));
			renderRow(Tr("transactions.field.updated_on", "Updated On"), FormatTimestamp(trx.updated_on));
			renderRow(Tr("transactions.field.notes", "Notes"), trx.notes);

			ImGui::EndTable();
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();
		ImGui::TextUnformatted(Tr("transactions.section.items", "Transaction Items").c_str());
		ImGui::Spacing();

		const ImGuiTableFlags itemsTableFlags =
			ImGuiTableFlags_Borders |
			ImGuiTableFlags_RowBg |
			ImGuiTableFlags_Resizable;

		if (ImGui::BeginTable("##TransactionViewItemsTable", 7, itemsTableFlags))
		{
			ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 36.0f);
			ImGui::TableSetupColumn(Tr("transactions.item.account", "Account").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.24f);
			ImGui::TableSetupColumn(Tr("transactions.item.partner", "Partner").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.22f);
			ImGui::TableSetupColumn(Tr("transactions.item.product", "Product").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.18f);
			ImGui::TableSetupColumn(Tr("transactions.item.quantity", "Qty").c_str(), ImGuiTableColumnFlags_WidthFixed, 65.0f);
			ImGui::TableSetupColumn(Tr("transactions.item.amount", "Amount").c_str(), ImGuiTableColumnFlags_WidthFixed, 110.0f);
			ImGui::TableSetupColumn(Tr("transactions.item.memo", "Memo").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.24f);
			ImGui::TableHeadersRow();

			for (const auto& item : trx.items)
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::Text("%d", item.line_number);

				ImGui::TableSetColumnIndex(1);
				ImGui::TextUnformatted(item.account_name.c_str());

				ImGui::TableSetColumnIndex(2);
				ImGui::TextUnformatted(item.partner_name.c_str());

				ImGui::TableSetColumnIndex(3);
				ImGui::TextUnformatted(item.product_name.empty() ? "-" : item.product_name.c_str());

				ImGui::TableSetColumnIndex(4);
				ImGui::Text("%.2f", item.quantity);

				ImGui::TableSetColumnIndex(5);
				ImGui::TextUnformatted(std::format("{:+.2f} {}", item.amount, currencyTag).c_str());

				ImGui::TableSetColumnIndex(6);
				ImGui::TextUnformatted(item.memo.empty() ? "-" : item.memo.c_str());
			}

			ImGui::EndTable();
		}
	}
	ImGui::EndChild();

	ImGui::Separator();
	ImGui::Spacing();

	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##switch_to_edit", Tr("common.edit", "Edit")).c_str(), buttonSize))
	{
		if (auto* trxData = GetData<tb::ui::TransactionViewData>())
		{
			m_errorMessage.clear();
			PopulateFormFromTransaction(trx);
			m_openedFromView = true;
			trxData->view_mode = tb::ui::TransactionViewMode::Edit;
		}
	}

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##close_view", Tr("common.close", "Close")).c_str(), buttonSize))
	{
		Close();
	}
}

void TransactionsView::RenderEditMode()
{
	const auto& theme = GetContext()->themeManager;

	if (m_isLoadingTransaction)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	if (!m_transaction.has_value())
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

	RenderTransactionForm(true);
}

void TransactionsView::RenderCreateMode()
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
				Tr("transactions.warning.no_active_book", "Please open a book first to manage its transactions.").c_str()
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

	RenderTransactionForm(false);
}

void TransactionsView::RenderTransactionForm(bool is_edit_mode)
{
	const auto& theme = GetContext()->themeManager;
	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);
	const std::string currencyTag = ResolveCurrencyTag(m_selectedCurrencyGuid);

	ImGui::BeginDisabled(m_isSubmitting);

	if (ImGui::BeginChild("##TransactionFormRegion", ImVec2(0.0f, -footerHeight)))
	{
		if (ImGui::BeginTable("##TransactionHeaderFormTable", 2, ImGuiTableFlags_PadOuterX | ImGuiTableFlags_SizingFixedFit))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 150.0f);
			ImGui::TableSetupColumn("Input", ImGuiTableColumnFlags_WidthStretch);

			// Description (required)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("transactions.field.description", "Description").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##trx_description", m_descriptionBuffer.data(), m_descriptionBuffer.size());

			// Posted Date (required YYYY-MM-DD)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("transactions.field.posted_date", "Posted Date").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(160.0f);
			ImGui::InputTextWithHint("##trx_posted_date", "YYYY-MM-DD", m_postedDateBuffer.data(), m_postedDateBuffer.size());

			// Currency (required)
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("transactions.field.currency", "Currency").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(260.0f);
			{
				std::string currencyPreview = Tr("transactions.placeholder.select_currency", "Select currency...");
				for (const auto& currency : m_currencies)
				{
					if (currency.guid == m_selectedCurrencyGuid)
					{
						currencyPreview = FormatCurrencyDisplay(currency);
						break;
					}
				}

				if (ImGui::BeginCombo("##trx_currency", currencyPreview.c_str()))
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

			// Entry Mode Toggle
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("transactions.field.entry_mode", "Entry Mode").c_str());
			ImGui::TableSetColumnIndex(1);
			{
				bool explicitMode = m_explicitMultiLineMode;
				if (ImGui::Checkbox(
					Tr("transactions.mode.explicit_toggle", "Manual multi-line entry (explicit zero-sum legs)").c_str(),
					&explicitMode))
				{
					ToggleEntryMode(explicitMode);
				}
			}

			// Offset Account (required when in Offset Mode)
			if (!m_explicitMultiLineMode)
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted(Tr("transactions.field.offset_account", "Offset Account").c_str());
				ImGui::TableSetColumnIndex(1);
				{
					const std::string offsetPreview = m_offsetAccountGuid.empty()
						? Tr("transactions.placeholder.select_offset_account", "Select contra / settlement account...")
						: m_offsetAccountName;
					const float clearBtnWidth = m_offsetAccountGuid.empty() ? 0.0f : 70.0f;
					const float selectBtnWidth = 90.0f;
					const float spacing = ImGui::GetStyle().ItemSpacing.x;
					const float textWidth = std::max(
						80.0f,
						ImGui::GetContentRegionAvail().x - selectBtnWidth - (clearBtnWidth > 0.0f ? (clearBtnWidth + spacing) : 0.0f) - spacing
					);

					ImGui::SetNextItemWidth(textWidth);
					std::string readOnlyOffset = offsetPreview;
					ImGui::InputText("##offset_account_preview", readOnlyOffset.data(), readOnlyOffset.size() + 1, ImGuiInputTextFlags_ReadOnly);

					ImGui::SameLine();
					if (auto style = theme.GetStyle("buttons.secondary");
						ImGui::Button(std::format("{}##select_offset_account", Tr("common.select", "Select...")).c_str(), ImVec2(selectBtnWidth, 0.0f)))
					{
						OpenAccountPicker(PickerTarget::FormOffsetAccount);
					}

					if (!m_offsetAccountGuid.empty())
					{
						ImGui::SameLine();
						if (auto style = theme.GetStyle("buttons.secondary");
							ImGui::Button(std::format("{}##clear_offset_account", Tr("common.clear", "Clear")).c_str(), ImVec2(clearBtnWidth, 0.0f)))
						{
							m_offsetAccountGuid.clear();
							m_offsetAccountName.clear();
						}
					}
				}
			}

			// Notes
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("transactions.field.notes", "Notes").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::InputTextMultiline(
				"##trx_notes",
				m_notesBuffer.data(),
				m_notesBuffer.size(),
				ImVec2(-FLT_MIN, 54.0f)
			);

			ImGui::EndTable();
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		// Line Items Header + Add Line Button + Double-Entry Status
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Tr("transactions.section.items", "Transaction Items").c_str());
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("+ {}##add_item_row", Tr("transactions.action.add_line", "Add Line")).c_str()))
		{
			FormItemRow newRow{};
			if (!m_formItems.empty())
			{
				newRow.partner_guid = m_formItems.back().partner_guid;
				newRow.partner_name = m_formItems.back().partner_name;
			}
			m_formItems.push_back(std::move(newRow));
		}

		const double linesSum = ComputeLinesSum();
		ImGui::SameLine();
		if (!m_explicitMultiLineMode)
		{
			auto style = theme.GetStyle("text.muted");
			const std::string targetLabel = m_offsetAccountName.empty() ? Tr("transactions.offset.unselected", "Offset Account") : m_offsetAccountName;
			ImGui::Text(
				"%s",
				std::format(
					"  |  {} ({}): {:+.2f} {}",
					Tr("transactions.offset.auto_leg_label", "Auto contra-entry on"),
					targetLabel,
					-linesSum,
					currencyTag
				).c_str()
			);
		}
		else
		{
			const bool isBalanced = (m_formItems.size() >= 2 && std::abs(linesSum) < 0.0005);
			auto style = theme.GetStyle(isBalanced ? "text.muted" : "colors.danger");
			ImGui::Text(
				"%s",
				std::format(
					"  |  {}: {:+.2f} {}",
					Tr("transactions.explicit.net_balance", "Net Balance (must be 0.00)"),
					linesSum,
					currencyTag
				).c_str()
			);
		}

		ImGui::Spacing();

		// Editable Transaction Items Table
		const ImGuiTableFlags itemsTableFlags =
			ImGuiTableFlags_Borders |
			ImGuiTableFlags_RowBg |
			ImGuiTableFlags_Resizable;

		std::optional<std::size_t> rowToRemove;
		if (ImGui::BeginTable("##TransactionFormItemsTable", 7, itemsTableFlags))
		{
			ImGui::TableSetupColumn(Tr("transactions.item.account", "Account *").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.24f);
			ImGui::TableSetupColumn(Tr("transactions.item.partner", "Partner *").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.22f);
			ImGui::TableSetupColumn(Tr("transactions.item.product", "Product").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.18f);
			ImGui::TableSetupColumn(Tr("transactions.item.quantity", "Qty").c_str(), ImGuiTableColumnFlags_WidthFixed, 75.0f);
			ImGui::TableSetupColumn(Tr("transactions.item.amount", "Amount *").c_str(), ImGuiTableColumnFlags_WidthFixed, 105.0f);
			ImGui::TableSetupColumn(Tr("transactions.item.memo", "Memo").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.20f);
			ImGui::TableSetupColumn("##item_actions", ImGuiTableColumnFlags_WidthFixed, 34.0f);
			ImGui::TableHeadersRow();

			for (std::size_t i = 0; i < m_formItems.size(); ++i)
			{
				auto& row = m_formItems[i];
				ImGui::TableNextRow();
				ImGui::PushID(static_cast<int>(i));

				// Account *
				ImGui::TableSetColumnIndex(0);
				{
					const std::string label = row.account_guid.empty()
						? Tr("common.select", "Select...")
						: row.account_name;
					if (ImGui::Button(std::format("{}##line_acc", label).c_str(), ImVec2(-FLT_MIN, 0.0f)))
					{
						OpenAccountPicker(PickerTarget::FormLineAccount, i);
					}
				}

				// Partner *
				ImGui::TableSetColumnIndex(1);
				{
					const std::string label = row.partner_guid.empty()
						? Tr("common.select", "Select...")
						: row.partner_name;
					if (ImGui::Button(std::format("{}##line_partner", label).c_str(), ImVec2(-FLT_MIN, 0.0f)))
					{
						OpenPartnerPicker(PickerTarget::FormLinePartner, i);
					}
				}

				// Product (optional)
				ImGui::TableSetColumnIndex(2);
				{
					const float clearW = row.product_guid.empty() ? 0.0f : 24.0f;
					const float selectW = std::max(40.0f, ImGui::GetContentRegionAvail().x - (clearW > 0.0f ? (clearW + ImGui::GetStyle().ItemSpacing.x) : 0.0f));
					const std::string label = row.product_guid.empty()
						? Tr("common.none", "None")
						: row.product_name;

					if (ImGui::Button(std::format("{}##line_prod", label).c_str(), ImVec2(selectW, 0.0f)))
					{
						OpenProductPicker(PickerTarget::FormLineProduct, i);
					}
					if (!row.product_guid.empty())
					{
						ImGui::SameLine();
						if (ImGui::Button("x##clear_line_prod", ImVec2(clearW, 0.0f)))
						{
							row.product_guid.clear();
							row.product_name.clear();
						}
					}
				}

				// Quantity
				ImGui::TableSetColumnIndex(3);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputDouble("##line_qty", &row.quantity, 0.0, 0.0, "%.2f");

				// Amount *
				ImGui::TableSetColumnIndex(4);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputDouble("##line_amt", &row.amount, 0.0, 0.0, "%.2f");

				// Memo
				ImGui::TableSetColumnIndex(5);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputText("##line_memo", row.memo_buffer.data(), row.memo_buffer.size());

				// Remove row button
				ImGui::TableSetColumnIndex(6);
				const std::size_t minRows = m_explicitMultiLineMode ? 2 : 1;
				ImGui::BeginDisabled(m_formItems.size() <= minRows);
				if (auto style = theme.GetStyle("buttons.danger");
					ImGui::Button("X##remove_line", ImVec2(-FLT_MIN, 0.0f)))
				{
					rowToRemove = i;
				}
				ImGui::EndDisabled();

				ImGui::PopID();
			}

			ImGui::EndTable();
		}

		if (rowToRemove.has_value() && *rowToRemove < m_formItems.size())
		{
			m_formItems.erase(m_formItems.begin() + static_cast<std::ptrdiff_t>(*rowToRemove));
		}

		if (!m_errorMessage.empty())
		{
			ImGui::Spacing();
			auto style = theme.GetStyle("colors.danger");
			ImGui::TextWrapped("%s", m_errorMessage.c_str());
		}
	}
	ImGui::EndChild();

	if (m_openAccountPopup)
	{
		ImGui::OpenPopup("##SelectAccountModal");
		m_openAccountPopup = false;
	}
	RenderAccountPickerModal();

	if (m_openPartnerPopup)
	{
		ImGui::OpenPopup("##SelectPartnerModal");
		m_openPartnerPopup = false;
	}
	RenderPartnerPickerModal();

	if (m_openProductPopup)
	{
		ImGui::OpenPopup("##SelectProductModal");
		m_openProductPopup = false;
	}
	RenderProductPickerModal();

	ImGui::Separator();
	ImGui::Spacing();

	if (auto style = theme.GetStyle("buttons.primary");
		ImGui::Button(std::format("{}##save_transaction", Tr("common.save", "Save")).c_str(), buttonSize))
	{
		const std::string trimmedDescription = TrimWhitespace(m_descriptionBuffer.data());
		const auto postedDateOpt = ParseDate(m_postedDateBuffer.data(), false);
		const double linesSum = ComputeLinesSum();

		bool hasInvalidLine = m_formItems.empty();
		for (const auto& row : m_formItems)
		{
			if (row.account_guid.empty() || row.partner_guid.empty() || std::abs(row.amount) < 0.000001)
			{
				hasInvalidLine = true;
				break;
			}
		}

		if (trimmedDescription.empty())
		{
			m_errorMessage = Tr("transactions.validation.description_required", "Description is required.");
		}
		else if (!postedDateOpt.has_value())
		{
			m_errorMessage = Tr("transactions.validation.posted_date_format", "Posted Date must use YYYY-MM-DD format.");
		}
		else if (m_selectedCurrencyGuid.empty())
		{
			m_errorMessage = Tr("transactions.validation.currency_required", "Currency is required.");
		}
		else if (!m_explicitMultiLineMode && m_offsetAccountGuid.empty())
		{
			m_errorMessage = Tr("transactions.validation.offset_account_required", "Offset Account is required.");
		}
		else if (hasInvalidLine)
		{
			m_errorMessage = Tr(
				"transactions.validation.items_required",
				"Every item line requires an Account, a Partner, and a non-zero Amount."
			);
		}
		else if (!m_explicitMultiLineMode && std::abs(linesSum) < 0.0005)
		{
			m_errorMessage = Tr(
				"transactions.validation.offset_nonzero",
				"Total item amount cannot be zero when using an Offset Account."
			);
		}
		else if (m_explicitMultiLineMode && (m_formItems.size() < 2 || std::abs(linesSum) >= 0.0005))
		{
			m_errorMessage = Tr(
				"transactions.validation.double_entry_balance",
				"Explicit multi-line mode requires at least two lines balancing to 0.00."
			);
		}
		else
		{
			m_errorMessage.clear();
			m_isSubmitting = true;

			if (is_edit_mode && m_transaction.has_value())
			{
				tb::dto::UpdateTransactionCommand cmd{};
				cmd.guid = m_transaction->guid;
				cmd.currency_guid = m_selectedCurrencyGuid;
				cmd.posted_date = *postedDateOpt;
				cmd.description = trimmedDescription;
				cmd.notes = std::string(m_notesBuffer.data());
				if (!m_explicitMultiLineMode)
				{
					cmd.offset_account_guid = m_offsetAccountGuid;
				}

				cmd.items.reserve(m_formItems.size());
				for (std::size_t i = 0; i < m_formItems.size(); ++i)
				{
					const auto& row = m_formItems[i];
					cmd.items.push_back(tb::dto::UpdateTransactionItemCommand{
						.guid = row.guid,
						.account_guid = row.account_guid,
						.partner_guid = row.partner_guid,
						.product_guid = row.product_guid,
						.line_number = static_cast<std::int32_t>(i + 1),
						.amount = row.amount,
						.quantity = row.quantity,
						.memo = std::string(row.memo_buffer.data())
						});
				}

				GetTransactionStore().UpdateTransaction(
					cmd,
					[this, alive = m_alive](const tb::ui::TransactionStore::TransactionResult& result) {
						if (!*alive)
						{
							return;
						}
						OnTransactionEdit(result);
					}
				);
			}
			else
			{
				tb::dto::CreateTransactionCommand cmd{};
				cmd.currency_guid = m_selectedCurrencyGuid;
				cmd.posted_date = *postedDateOpt;
				cmd.description = trimmedDescription;
				cmd.notes = std::string(m_notesBuffer.data());
				if (!m_explicitMultiLineMode)
				{
					cmd.offset_account_guid = m_offsetAccountGuid;
				}

				cmd.items.reserve(m_formItems.size());
				for (std::size_t i = 0; i < m_formItems.size(); ++i)
				{
					const auto& row = m_formItems[i];
					cmd.items.push_back(tb::dto::CreateTransactionItemCommand{
						.account_guid = row.account_guid,
						.partner_guid = row.partner_guid,
						.product_guid = row.product_guid,
						.line_number = static_cast<std::int32_t>(i + 1),
						.amount = row.amount,
						.quantity = row.quantity,
						.memo = std::string(row.memo_buffer.data())
						});
				}

				GetTransactionStore().CreateTransaction(
					cmd,
					[this, alive = m_alive](const tb::ui::TransactionStore::TransactionResult& result) {
						if (!*alive)
						{
							return;
						}
						OnTransactionCreate(result);
					}
				);
			}
		}
	}

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##cancel_transaction", Tr("common.cancel", "Cancel")).c_str(), buttonSize))
	{
		m_errorMessage.clear();
		if (is_edit_mode && m_openedFromView)
		{
			m_openedFromView = false;
			if (auto* trxData = GetData<tb::ui::TransactionViewData>())
			{
				trxData->view_mode = tb::ui::TransactionViewMode::View;
			}
		}
		else
		{
			Close();
		}
	}

	ImGui::EndDisabled();
}

void TransactionsView::RenderAccountPickerModal()
{
	const auto& theme = GetContext()->themeManager;
	ImGui::SetNextWindowSize(ImVec2(640.0f, 420.0f), ImGuiCond_Appearing);

	if (!ImGui::BeginPopupModal("##SelectAccountModal", nullptr, ImGuiWindowFlags_NoSavedSettings))
	{
		return;
	}

	if (m_closeAccountPopup)
	{
		m_closeAccountPopup = false;
		ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		return;
	}

	ImGui::TextUnformatted(Tr("transactions.modal.select_account", "Select Account").c_str());
	ImGui::Separator();

	ImGui::SetNextItemWidth(260.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##account_picker_search",
		Tr("accounts.search.placeholder", "Search accounts...").c_str(),
		m_accountPickerSearchBuffer.data(),
		m_accountPickerSearchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##account_picker_search_btn", Tr("common.search", "Search")).c_str()) || submitSearch)
	{
		m_accountPickerActiveSearch = TrimWhitespace(m_accountPickerSearchBuffer.data());
		m_accountPickerPage = 0;
		FetchPickerAccounts(0);
	}

	if (!m_accountPickerActiveSearch.empty() || m_accountPickerSearchBuffer[0] != '\0')
	{
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("{}##account_picker_clear_btn", Tr("common.clear", "Clear")).c_str()))
		{
			m_accountPickerSearchBuffer[0] = '\0';
			m_accountPickerActiveSearch.clear();
			m_accountPickerPage = 0;
			FetchPickerAccounts(0);
		}
	}

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImGuiTableFlags tableFlags =
		ImGuiTableFlags_Borders |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_ScrollY;

	if (ImGui::BeginTable("##PickerAccountsTable", 3, tableFlags, ImVec2(0.0f, -footerHeight)))
	{
		ImGui::TableSetupColumn(Tr("accounts.field.name", "Name").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.56f);
		ImGui::TableSetupColumn(Tr("accounts.field.type", "Type").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.28f);
		ImGui::TableSetupColumn(Tr("common.actions", "Actions").c_str(), ImGuiTableColumnFlags_WidthFixed, 85.0f);
		ImGui::TableHeadersRow();

		for (const auto& candidate : m_accountPickerItems)
		{
			ImGui::TableNextRow();
			ImGui::PushID(candidate.guid.c_str());

			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(FormatThreePartDisplayName(candidate).c_str());

			ImGui::TableSetColumnIndex(1);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(candidate.account_type_label.empty() ? "-" : candidate.account_type_label.c_str());
			}

			ImGui::TableSetColumnIndex(2);
			if (auto style = theme.GetStyle("buttons.primary");
				ImGui::SmallButton(Tr("common.choose", "Select").c_str()))
			{
				const std::string displayName = FormatAccountWithType(candidate);
				if (m_pickerTarget == PickerTarget::FilterAccount)
				{
					m_filterAccountGuid = candidate.guid;
					m_filterAccountName = displayName;
					FetchTransactionsPage(0);
				}
				else if (m_pickerTarget == PickerTarget::FormOffsetAccount)
				{
					m_offsetAccountGuid = candidate.guid;
					m_offsetAccountName = displayName;
				}
				else if (m_pickerTarget == PickerTarget::FormLineAccount && m_pickerTargetLineIndex < m_formItems.size())
				{
					m_formItems[m_pickerTargetLineIndex].account_guid = candidate.guid;
					m_formItems[m_pickerTargetLineIndex].account_name = displayName;
				}
				m_closeAccountPopup = true;
			}

			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	ImGui::Separator();
	const bool canPrev = !m_isLoadingAccountPicker && m_accountPickerPage > 0;
	const bool canNext = !m_isLoadingAccountPicker && m_accountPickerItems.size() == m_accountPickerPageSize;

	ImGui::BeginDisabled(!canPrev);
	if (ImGui::Button(std::format("{}##account_picker_prev", Tr("common.previous", "Previous")).c_str()))
	{
		FetchPickerAccounts(m_accountPickerPage - 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::Text("%s %u", Tr("common.page", "Page").c_str(), m_accountPickerPage + 1);

	ImGui::SameLine();
	ImGui::BeginDisabled(!canNext);
	if (ImGui::Button(std::format("{}##account_picker_next", Tr("common.next", "Next")).c_str()))
	{
		FetchPickerAccounts(m_accountPickerPage + 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##account_picker_close", Tr("common.close", "Close")).c_str()))
	{
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}

void TransactionsView::RenderPartnerPickerModal()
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

	ImGui::TextUnformatted(Tr("transactions.modal.select_partner", "Select Partner").c_str());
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
				const std::string displayName = FormatThreePartDisplayName(candidate);
				if (m_pickerTarget == PickerTarget::FilterPartner)
				{
					m_filterPartnerGuid = candidate.guid;
					m_filterPartnerName = displayName;
					FetchTransactionsPage(0);
				}
				else if (m_pickerTarget == PickerTarget::FormLinePartner && m_pickerTargetLineIndex < m_formItems.size())
				{
					m_formItems[m_pickerTargetLineIndex].partner_guid = candidate.guid;
					m_formItems[m_pickerTargetLineIndex].partner_name = displayName;
				}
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

void TransactionsView::RenderProductPickerModal()
{
	const auto& theme = GetContext()->themeManager;
	ImGui::SetNextWindowSize(ImVec2(620.0f, 400.0f), ImGuiCond_Appearing);

	if (!ImGui::BeginPopupModal("##SelectProductModal", nullptr, ImGuiWindowFlags_NoSavedSettings))
	{
		return;
	}

	if (m_closeProductPopup)
	{
		m_closeProductPopup = false;
		ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		return;
	}

	ImGui::TextUnformatted(Tr("transactions.modal.select_product", "Select Product").c_str());
	ImGui::Separator();

	ImGui::SetNextItemWidth(260.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##product_picker_search",
		Tr("products.search.placeholder", "Search products...").c_str(),
		m_productPickerSearchBuffer.data(),
		m_productPickerSearchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##product_picker_search_btn", Tr("common.search", "Search")).c_str()) || submitSearch)
	{
		m_productPickerActiveSearch = TrimWhitespace(m_productPickerSearchBuffer.data());
		m_productPickerPage = 0;
		FetchPickerProducts(0);
	}

	if (!m_productPickerActiveSearch.empty() || m_productPickerSearchBuffer[0] != '\0')
	{
		ImGui::SameLine();
		if (auto style = theme.GetStyle("buttons.secondary");
			ImGui::Button(std::format("{}##product_picker_clear_btn", Tr("common.clear", "Clear")).c_str()))
		{
			m_productPickerSearchBuffer[0] = '\0';
			m_productPickerActiveSearch.clear();
			m_productPickerPage = 0;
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

		for (const auto& candidate : m_productPickerItems)
		{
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
			if (auto style = theme.GetStyle("buttons.primary");
				ImGui::SmallButton(Tr("common.choose", "Select").c_str()))
			{
				if (m_pickerTarget == PickerTarget::FilterProduct)
				{
					m_filterProductGuid = candidate.guid;
					m_filterProductName = candidate.name;
					FetchTransactionsPage(0);
				}
				else if (m_pickerTarget == PickerTarget::FormLineProduct && m_pickerTargetLineIndex < m_formItems.size())
				{
					auto& row = m_formItems[m_pickerTargetLineIndex];
					row.product_guid = candidate.guid;
					row.product_name = candidate.name;

					// Auto-populate partner and default amount from the selected product when unset.
					if (row.partner_guid.empty() && !candidate.partner_guid.empty())
					{
						row.partner_guid = candidate.partner_guid;
						row.partner_name = candidate.partner_name;
					}
					if (std::abs(row.amount) < 0.000001 && candidate.price > 0.0)
					{
						const double qty = (row.quantity > 0.0) ? row.quantity : 1.0;
						row.amount = candidate.price * qty;
					}
					if (row.memo_buffer[0] == '\0')
					{
						CopyToBuffer(candidate.name, row.memo_buffer);
					}
				}
				m_closeProductPopup = true;
			}

			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	ImGui::Separator();
	const bool canPrev = !m_isLoadingProductPicker && m_productPickerPage > 0;
	const bool canNext = !m_isLoadingProductPicker && m_productPickerItems.size() == m_productPickerPageSize;

	ImGui::BeginDisabled(!canPrev);
	if (ImGui::Button(std::format("{}##product_picker_prev", Tr("common.previous", "Previous")).c_str()))
	{
		FetchPickerProducts(m_productPickerPage - 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::Text("%s %u", Tr("common.page", "Page").c_str(), m_productPickerPage + 1);

	ImGui::SameLine();
	ImGui::BeginDisabled(!canNext);
	if (ImGui::Button(std::format("{}##product_picker_next", Tr("common.next", "Next")).c_str()))
	{
		FetchPickerProducts(m_productPickerPage + 1);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (auto style = theme.GetStyle("buttons.secondary");
		ImGui::Button(std::format("{}##product_picker_close", Tr("common.close", "Close")).c_str()))
	{
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}

void TransactionsView::OpenAccountPicker(PickerTarget target, std::size_t line_index)
{
	m_pickerTarget = target;
	m_pickerTargetLineIndex = line_index;
	m_accountPickerSearchBuffer[0] = '\0';
	m_accountPickerActiveSearch.clear();
	m_accountPickerPage = 0;
	m_openAccountPopup = true;
	m_closeAccountPopup = false;
	FetchPickerAccounts(0);
}

void TransactionsView::OpenPartnerPicker(PickerTarget target, std::size_t line_index)
{
	m_pickerTarget = target;
	m_pickerTargetLineIndex = line_index;
	m_partnerPickerSearchBuffer[0] = '\0';
	m_partnerPickerActiveSearch.clear();
	m_partnerPickerPage = 0;
	m_openPartnerPopup = true;
	m_closePartnerPopup = false;
	FetchPickerPartners(0);
}

void TransactionsView::OpenProductPicker(PickerTarget target, std::size_t line_index)
{
	m_pickerTarget = target;
	m_pickerTargetLineIndex = line_index;
	m_productPickerSearchBuffer[0] = '\0';
	m_productPickerActiveSearch.clear();
	m_productPickerPage = 0;
	m_openProductPopup = true;
	m_closeProductPopup = false;
	FetchPickerProducts(0);
}

void TransactionsView::FetchTransactionsPage(std::uint32_t page, bool force_refresh)
{
	m_hasFetchedInitialPage = true;
	m_isLoadingList = true;
	m_currentPage = page;
	const auto requestToken = ++m_listLoadGeneration;
	const auto filter = BuildCurrentListFilter();

	GetTransactionStore().GetPage(
		page,
		m_pageSize,
		[this, alive = m_alive, requestedPage = page, requestToken](const tb::ui::TransactionStore::TransactionListResult& result) {
			if (!*alive || requestToken != m_listLoadGeneration)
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
			m_transactions = result.data;

			auto& store = GetTransactionStore();
			m_hadTotalCount = store.HasTotalCount();
			m_lastKnownTotalCount = store.GetTotalCount();
		},
		filter,
		force_refresh
	);
}

void TransactionsView::FetchPickerAccounts(std::uint32_t page)
{
	m_isLoadingAccountPicker = true;
	m_accountPickerPage = page;

	tb::dto::QueryAccountCommand filter{};
	filter.search_term = m_accountPickerActiveSearch;

	GetAccountStore().GetPage(
		page,
		m_accountPickerPageSize,
		[this, alive = m_alive, requestedPage = page](const tb::ui::AccountStore::AccountListResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingAccountPicker = false;
			if (!result.error)
			{
				m_accountPickerPage = requestedPage;
				m_accountPickerItems = result.data;
			}
		},
		filter
	);
}

void TransactionsView::FetchPickerPartners(std::uint32_t page)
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

void TransactionsView::FetchPickerProducts(std::uint32_t page)
{
	m_isLoadingProductPicker = true;
	m_productPickerPage = page;

	tb::dto::QueryProductCommand filter{};
	filter.search_term = m_productPickerActiveSearch;

	GetProductStore().GetPage(
		page,
		m_productPickerPageSize,
		[this, alive = m_alive, requestedPage = page](const tb::ui::ProductStore::ProductListResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingProductPicker = false;
			if (!result.error)
			{
				m_productPickerPage = requestedPage;
				m_productPickerItems = result.data;
			}
		},
		filter
	);
}

void TransactionsView::LoadTransactionForDetail(const std::string& guid)
{
	m_transactionLoadRequested = true;
	m_isLoadingTransaction = true;

	GetTransactionStore().GetTransaction(
		guid,
		[this, alive = m_alive](const tb::ui::TransactionStore::TransactionResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingTransaction = false;
			if (result.error)
			{
				m_errorMessage = result.error_message;
				return;
			}

			m_errorMessage.clear();
			m_transaction = result.data;
			PopulateFormFromTransaction(*m_transaction);
		}
	);
}

void TransactionsView::LoadFormLookups()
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
			if (auto* trxData = GetData<tb::ui::TransactionViewData>();
				trxData && trxData->view_mode == tb::ui::TransactionViewMode::Create &&
				m_selectedCurrencyGuid.empty() && !m_currencies.empty())
			{
				m_selectedCurrencyGuid = m_currencies.front().guid;
			}
		}
	);
}

void TransactionsView::PopulateFormFromTransaction(const tb::dto::Transaction& transaction)
{
	CopyToBuffer(FormatDate(transaction.posted_date), m_postedDateBuffer);
	CopyToBuffer(transaction.description, m_descriptionBuffer);
	CopyToBuffer(transaction.notes, m_notesBuffer);
	m_selectedCurrencyGuid = transaction.currency_guid;

	m_offsetAccountGuid.clear();
	m_offsetAccountName.clear();
	m_formItems.clear();

	// Detect whether the trailing line acts as a single balancing contra entry for the preceding lines.
	bool canPresentAsOffset = false;
	if (transaction.items.size() >= 2)
	{
		double leadingSum = 0.0;
		for (std::size_t i = 0; i + 1 < transaction.items.size(); ++i)
		{
			leadingSum += transaction.items[i].amount;
		}
		if (std::abs(leadingSum + transaction.items.back().amount) < 0.0005 && std::abs(leadingSum) >= 0.0005)
		{
			canPresentAsOffset = true;
		}
	}

	const std::size_t editableItemCount = canPresentAsOffset
		? (transaction.items.size() - 1)
		: transaction.items.size();

	m_explicitMultiLineMode = !canPresentAsOffset;
	if (canPresentAsOffset)
	{
		const auto& trailing = transaction.items.back();
		m_offsetAccountGuid = trailing.account_guid;
		m_offsetAccountName = trailing.account_name;
	}

	m_formItems.reserve(editableItemCount);
	for (std::size_t i = 0; i < editableItemCount; ++i)
	{
		const auto& src = transaction.items[i];
		FormItemRow row{};
		row.guid = src.guid;
		row.account_guid = src.account_guid;
		row.account_name = src.account_name;
		row.partner_guid = src.partner_guid;
		row.partner_name = src.partner_name;
		row.product_guid = src.product_guid;
		row.product_name = src.product_name;
		row.amount = src.amount;
		row.quantity = src.quantity;
		CopyToBuffer(src.memo, row.memo_buffer);
		m_formItems.push_back(std::move(row));
	}

	if (m_formItems.empty())
	{
		m_formItems.emplace_back();
	}
}

void TransactionsView::ResetFormForCreate()
{
	CopyToBuffer(TodayDateString(), m_postedDateBuffer);
	m_descriptionBuffer[0] = '\0';
	m_notesBuffer[0] = '\0';
	m_selectedCurrencyGuid.clear();

	m_explicitMultiLineMode = false;
	m_offsetAccountGuid.clear();
	m_offsetAccountName.clear();

	m_formItems.clear();
	m_formItems.emplace_back();
	m_errorMessage.clear();
}

void TransactionsView::ToggleEntryMode(bool explicit_multi_line)
{
	if (m_explicitMultiLineMode == explicit_multi_line)
	{
		return;
	}

	m_explicitMultiLineMode = explicit_multi_line;
	if (m_explicitMultiLineMode)
	{
		// Materialize the contra line in the table so switching to explicit mode preserves the full entry.
		const double currentSum = ComputeLinesSum();
		if (!m_offsetAccountGuid.empty() && std::abs(currentSum) >= 0.0005)
		{
			FormItemRow contra{};
			contra.account_guid = m_offsetAccountGuid;
			contra.account_name = m_offsetAccountName;
			if (!m_formItems.empty())
			{
				contra.partner_guid = m_formItems.front().partner_guid;
				contra.partner_name = m_formItems.front().partner_name;
				contra.memo_buffer = m_formItems.front().memo_buffer;
			}
			contra.amount = -currentSum;
			contra.quantity = 0.0;
			m_formItems.push_back(std::move(contra));
		}
		while (m_formItems.size() < 2)
		{
			m_formItems.emplace_back();
		}
	}
	else
	{
		if (m_formItems.size() >= 2 && std::abs(ComputeLinesSum()) < 0.0005)
		{
			const auto& trailing = m_formItems.back();
			if (!trailing.account_guid.empty())
			{
				m_offsetAccountGuid = trailing.account_guid;
				m_offsetAccountName = trailing.account_name;
			}
			m_formItems.pop_back();
		}
		if (m_formItems.empty())
		{
			m_formItems.emplace_back();
		}
	}
}

void TransactionsView::OnTransactionCreate(const tb::ui::TransactionStore::TransactionResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	Close();
}

void TransactionsView::OnTransactionEdit(const tb::ui::TransactionStore::TransactionResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	m_errorMessage.clear();
	m_transaction = result.data;

	if (m_openedFromView)
	{
		m_openedFromView = false;
		if (auto* trxData = GetData<tb::ui::TransactionViewData>())
		{
			trxData->view_mode = tb::ui::TransactionViewMode::View;
		}
	}
	else
	{
		Close();
	}
}

tb::dto::QueryTransactionCommand TransactionsView::BuildCurrentListFilter() const
{
	tb::dto::QueryTransactionCommand filter{};
	filter.search_term = m_activeSearchTerm;
	filter.currency_guid = m_filterCurrencyGuid;
	filter.account_guid = m_filterAccountGuid;
	filter.partner_guid = m_filterPartnerGuid;
	filter.product_guid = m_filterProductGuid;

	if (auto fromOpt = ParseDate(m_activePostedFrom, false))
	{
		filter.posted_date_from = *fromOpt;
	}
	if (auto toOpt = ParseDate(m_activePostedTo, true))
	{
		filter.posted_date_to = *toOpt;
	}
	if (m_useMinAmountFilter)
	{
		filter.min_amount = m_filterMinAmount;
	}
	if (m_useMaxAmountFilter)
	{
		filter.max_amount = m_filterMaxAmount;
	}

	return filter;
}

double TransactionsView::ComputeLinesSum() const noexcept
{
	double sum = 0.0;
	for (const auto& row : m_formItems)
	{
		sum += row.amount;
	}
	return sum;
}

std::string TransactionsView::ResolveCurrencyTag(const std::string& currency_guid) const
{
	for (const auto& currency : m_currencies)
	{
		if (currency.guid == currency_guid)
		{
			return !currency.symbol.empty() ? currency.symbol : currency.code;
		}
	}
	return {};
}

tb::ui::BookStore& TransactionsView::GetBookStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::BookStore>();
}

tb::ui::TransactionStore& TransactionsView::GetTransactionStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::TransactionStore>();
}

tb::ui::AccountStore& TransactionsView::GetAccountStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::AccountStore>();
}

tb::ui::PartnerStore& TransactionsView::GetPartnerStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::PartnerStore>();
}

tb::ui::ProductStore& TransactionsView::GetProductStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::ProductStore>();
}

tb::ui::CurrencyStore& TransactionsView::GetCurrencyStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::CurrencyStore>();
}

std::string TransactionsView::Tr(std::string_view key, std::string_view fallback) const
{
	if (GetContext() && GetContext()->i18n.HasKey(key))
	{
		return GetContext()->i18n.GetText(key);
	}
	return std::string(fallback);
}

} // ns tb::ui