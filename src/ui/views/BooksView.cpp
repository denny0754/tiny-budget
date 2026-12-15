#include "events/PushView.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/views/BooksView.hpp"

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

BooksView::BooksView(
	std::unique_ptr<tb::ui::ViewContext> context,
	std::unique_ptr<tb::ui::ViewData> data
)
	: GenericView(std::move(context), std::move(data))
{
}

BooksView::~BooksView()
{
	*m_alive = false;
}

void BooksView::Update()
{
	auto* bookData = GetData<tb::ui::BookViewData>();
	if (!bookData)
	{
		return;
	}

	if (bookData->view_mode == tb::ui::BookViewMode::List)
	{
		if (!m_hasFetchedInitialPage && !m_isLoadingList)
		{
			FetchPage(0);
			return;
		}

		// Re-fetch the current page when another BooksView mutates or invalidates BookStore's cache.
		auto& store = GetBookStore();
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
	else if (bookData->view_mode == tb::ui::BookViewMode::View || bookData->view_mode == tb::ui::BookViewMode::Edit)
	{
		if (!m_bookLoadRequested && !m_book.has_value())
		{
			if (bookData->book_guid.has_value() && !bookData->book_guid->empty())
			{
				LoadBookForDetail(*bookData->book_guid);
			}
			else
			{
				m_bookLoadRequested = true;
				m_errorMessage = Tr("books.error.missing_id", "Missing book identifier.");
			}
		}
	}
}

tb::ui::LayerType BooksView::GetLayerType()
{
	return tb::ui::LayerType::User;
}

void BooksView::Render()
{
	auto* bookData = GetData<tb::ui::BookViewData>();
	if (!bookData)
	{
		TB_LOG_CORE_CRT("Book data is null. Render is cancelled.");
		Close();
		return;
	}

	std::string visibleTitle;
	ImVec2 initialSize(540.0f, 420.0f);
	ImVec2 minSize(400.0f, 280.0f);

	switch (bookData->view_mode)
	{
	case tb::ui::BookViewMode::List:
	visibleTitle = Tr("books.window.list", "Books");
	initialSize = ImVec2(920.0f, 540.0f);
	minSize = ImVec2(680.0f, 340.0f);
	break;
	case tb::ui::BookViewMode::View:
	visibleTitle = m_book.has_value()
		? std::format("{} - {}", Tr("books.window.view", "Book Details"), m_book->name)
		: Tr("books.window.view", "Book Details");
	initialSize = ImVec2(540.0f, 400.0f);
	break;
	case tb::ui::BookViewMode::Edit:
	visibleTitle = m_book.has_value()
		? std::format("{} - {}", Tr("books.window.edit", "Edit Book"), m_book->name)
		: Tr("books.window.edit", "Edit Book");
	initialSize = ImVec2(540.0f, 420.0f);
	break;
	case tb::ui::BookViewMode::Create:
	visibleTitle = Tr("books.window.create", "Create Book");
	initialSize = ImVec2(540.0f, 420.0f);
	break;
	}

	// Suffix with the instance view GUID so multiple open BooksView windows never collide
	// and in-place View <-> Edit mode switches preserve window geometry and state.
	const std::string windowTitle = std::format("{}###BooksView_{}", visibleTitle, GetViewGuid());

	// Apply suitable initial dimensions on first open while allowing manual user resizing afterward.
	ImGui::SetNextWindowSize(initialSize, ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(minSize, ImVec2(FLT_MAX, FLT_MAX));

	bool open = !ShouldClose();
	if (ImGui::Begin(windowTitle.c_str(), &open))
	{
		switch (bookData->view_mode)
		{
		case tb::ui::BookViewMode::Create:
		RenderCreateMode();
		break;
		case tb::ui::BookViewMode::Edit:
		RenderEditMode();
		break;
		case tb::ui::BookViewMode::View:
		RenderViewMode();
		break;
		case tb::ui::BookViewMode::List:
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

void BooksView::RenderListMode()
{
	auto& store = GetBookStore();
	const auto& theme = GetContext()->themeManager;

	if (auto style = theme.GetStyle("buttons.primary");
		ImGui::Button(std::format("{}##create_book", Tr("books.action.create", "Create")).c_str()))
	{
		TB_CREATE_PUSH_VIEW_EVENT_CMD(
			GetContext()->eventDispatcher,
			BooksView,
			std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::Create)
		);
	}

	ImGui::SameLine();
	ImGui::SetNextItemWidth(240.0f);
	const bool submitSearch = ImGui::InputTextWithHint(
		"##book_search",
		Tr("books.search.placeholder", "Search books...").c_str(),
		m_searchBuffer.data(),
		m_searchBuffer.size(),
		ImGuiInputTextFlags_EnterReturnsTrue
	);

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##search_books", Tr("common.search", "Search")).c_str()) || submitSearch)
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
	if (ImGui::Button(std::format("{}##refresh_books", Tr("common.refresh", "Refresh")).c_str()))
	{
		// Passing force_refresh = true invalidates BookStore's cache and reloads the current page slice.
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
	if (ImGui::BeginTable("BooksTable", 4, tableFlags, ImVec2(0.0f, -footerHeight)))
	{
		ImGui::TableSetupColumn(Tr("books.field.name", "Name").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.28f);
		ImGui::TableSetupColumn(Tr("books.field.description", "Description").c_str(), ImGuiTableColumnFlags_WidthStretch, 0.37f);
		ImGui::TableSetupColumn(Tr("books.field.updated_on", "Updated On").c_str(), ImGuiTableColumnFlags_WidthFixed, 130.0f);
		ImGui::TableSetupColumn(Tr("common.actions", "Actions").c_str(), ImGuiTableColumnFlags_WidthFixed, 230.0f);
		ImGui::TableHeadersRow();

		for (const auto& book : m_books)
		{
			const bool isActive = store.IsActiveBook(book.guid);

			ImGui::TableNextRow();
			// Scope ImGui IDs per book GUID so row action buttons do not collide across rows.
			ImGui::PushID(book.guid.c_str());

			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(book.name.c_str());

			ImGui::TableSetColumnIndex(1);
			{
				auto style = theme.GetStyle("text.muted");
				ImGui::TextUnformatted(book.description.c_str());
			}

			ImGui::TableSetColumnIndex(2);
			{
				auto style = theme.GetStyle("text.muted");
				const std::string updatedStr = FormatTimestamp(book.updated_on);
				ImGui::TextUnformatted(updatedStr.c_str());
			}

			ImGui::TableSetColumnIndex(3);
			if (isActive)
			{
				const float radius = 5.0f;
				const float diameter = radius * 2.0f;
				const float rowHeight = ImGui::GetFrameHeight();
				const ImVec2 cursorPos = ImGui::GetCursorScreenPos();
				const ImVec2 circleCenter(cursorPos.x + radius, cursorPos.y + rowHeight * 0.5f);

				ImGui::GetWindowDrawList()->AddCircleFilled(circleCenter, radius, IM_COL32(16, 185, 129, 255));
				ImGui::Dummy(ImVec2(diameter, rowHeight));
				ImGui::SameLine(0.0f, 4.0f);
				ImGui::AlignTextToFramePadding();

				auto style = theme.GetStyle("colors.success");
				ImGui::TextUnformatted(Tr("books.status.active", "Active").c_str());
			}
			else
			{
				if (auto style = theme.GetStyle("buttons.primary");
					ImGui::SmallButton(Tr("books.action.open", "Open").c_str()))
				{
					store.SetActiveBook(book);
				}
			}

			ImGui::SameLine();
			if (ImGui::SmallButton(Tr("common.view", "View").c_str()))
			{
				TB_CREATE_PUSH_VIEW_EVENT_CMD(
					GetContext()->eventDispatcher,
					BooksView,
					std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::View, book.guid)
				);
			}

			ImGui::SameLine();
			if (auto style = theme.GetStyle("buttons.secondary");
				ImGui::SmallButton(Tr("common.edit", "Edit").c_str()))
			{
				TB_CREATE_PUSH_VIEW_EVENT_CMD(
					GetContext()->eventDispatcher,
					BooksView,
					std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::Edit, book.guid)
				);
			}

			ImGui::SameLine();
			if (auto style = theme.GetStyle("buttons.danger");
				ImGui::SmallButton(Tr("common.delete", "Delete").c_str()))
			{
				m_pendingDeleteGuid = book.guid;
				m_pendingDeleteName = book.name;
				m_openDeletePopup = true;
				m_closeDeletePopup = false;
			}

			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	// Open the confirmation modal outside the row PushID scope so OpenPopup and BeginPopupModal match IDs.
	if (m_openDeletePopup)
	{
		ImGui::OpenPopup("##ConfirmDeleteBookModal");
		m_openDeletePopup = false;
	}

	if (ImGui::BeginPopupModal("##ConfirmDeleteBookModal", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		// CloseCurrentPopup() must run inside the active BeginPopupModal scope rather than an async store callback.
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
				Tr("books.delete.confirm_prompt", "Are you sure you want to delete"),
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
			store.DeleteBook(
				targetGuid,
				[this, alive = m_alive](const tb::ui::BookStore::DeleteBookResult& result) {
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
						if (m_books.size() == 1 && m_currentPage > 0)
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
	// BookStore's total count reflects unfiltered rows when a search filter is active.
	const bool hasExactTotal = m_activeSearchTerm.empty() && store.HasTotalCount();
	const std::uint32_t totalPages = hasExactTotal ? std::max<std::uint32_t>(1, store.GetTotalPages(m_pageSize)) : 0;

	const bool canGoPrev = !m_isLoadingList && m_currentPage > 0;
	const bool canGoNext = !m_isLoadingList && (
		hasExactTotal
		? ((m_currentPage + 1) < totalPages)
		: (m_books.size() == m_pageSize)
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
					Tr("books.total_suffix", "total")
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

void BooksView::RenderViewMode()
{
	if (m_isLoadingBook)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	if (!m_book.has_value())
	{
		if (ImGui::BeginChild("##ViewErrorRegion", ImVec2(0.0f, -footerHeight)))
		{
			if (!m_errorMessage.empty())
			{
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

	const auto& book = *m_book;

	if (ImGui::BeginChild("##ViewDetailsRegion", ImVec2(0.0f, -footerHeight)))
	{
		const ImGuiTableFlags detailTableFlags =
			ImGuiTableFlags_BordersInnerH |
			ImGuiTableFlags_PadOuterX |
			ImGuiTableFlags_SizingFixedFit;

		if (ImGui::BeginTable("##BookViewTable", 2, detailTableFlags))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 120.0f);
			ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(Tr("books.field.name", "Name").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::TextWrapped("%s", book.name.c_str());

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(Tr("books.field.created_on", "Created On").c_str());
			ImGui::TableSetColumnIndex(1);
			const std::string createdStr = FormatTimestamp(book.created_on);
			ImGui::TextUnformatted(createdStr.c_str());

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(Tr("books.field.updated_on", "Updated On").c_str());
			ImGui::TableSetColumnIndex(1);
			const std::string updatedStr = FormatTimestamp(book.updated_on);
			ImGui::TextUnformatted(updatedStr.c_str());

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(Tr("books.field.description", "Description").c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::TextWrapped("%s", book.description.empty() ? "-" : book.description.c_str());

			ImGui::EndTable();
		}
	}
	ImGui::EndChild();

	ImGui::Separator();
	ImGui::Spacing();

	if (ImGui::Button(std::format("{}##switch_to_edit", Tr("common.edit", "Edit")).c_str(), buttonSize))
	{
		if (auto* bookData = GetData<tb::ui::BookViewData>())
		{
			m_errorMessage.clear();
			PopulateFormFromBook(book);
			// Track that Edit mode was entered in-place from View so Cancel/Save returns to View.
			m_openedFromView = true;
			bookData->view_mode = tb::ui::BookViewMode::Edit;
		}
	}

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##close_view", Tr("common.close", "Close")).c_str(), buttonSize))
	{
		Close();
	}
}

void BooksView::RenderEditMode()
{
	if (m_isLoadingBook)
	{
		ImGui::TextUnformatted(Tr("common.loading", "Loading...").c_str());
		return;
	}

	if (!m_book.has_value())
	{
		const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
		if (ImGui::BeginChild("##EditErrorRegion", ImVec2(0.0f, -footerHeight)))
		{
			if (!m_errorMessage.empty())
			{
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

	RenderBookForm(true);
}

void BooksView::RenderCreateMode()
{
	RenderBookForm(false);
}

void BooksView::RenderBookForm(bool is_edit_mode)
{
	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	const ImVec2 buttonSize(100.0f, 0.0f);

	ImGui::BeginDisabled(m_isSubmitting);

	if (ImGui::BeginChild("##BookFormRegion", ImVec2(0.0f, -footerHeight)))
	{
		if (ImGui::BeginTable("##BookFormTable", 2, ImGuiTableFlags_PadOuterX | ImGuiTableFlags_SizingFixedFit))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 120.0f);
			ImGui::TableSetupColumn("Input", ImGuiTableColumnFlags_WidthStretch);

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("books.field.name", "Name").c_str());

			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##book_name", m_nameBuffer.data(), m_nameBuffer.size());

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Tr("books.field.description", "Description").c_str());

			ImGui::TableSetColumnIndex(1);
			// Stretch the description field to fill available vertical space above any validation message.
			const float errorReserve = m_errorMessage.empty()
				? 0.0f
				: (ImGui::GetTextLineHeightWithSpacing() * 2.0f + ImGui::GetStyle().ItemSpacing.y);
			const float descriptionHeight = std::max(140.0f, ImGui::GetContentRegionAvail().y - errorReserve);
			ImGui::InputTextMultiline(
				"##book_description",
				m_descriptionBuffer.data(),
				m_descriptionBuffer.size(),
				ImVec2(-FLT_MIN, descriptionHeight)
			);

			ImGui::EndTable();
		}

		if (!m_errorMessage.empty())
		{
			ImGui::Spacing();
			ImGui::TextWrapped("%s", m_errorMessage.c_str());
		}
	}
	ImGui::EndChild();

	ImGui::Separator();
	ImGui::Spacing();

	if (ImGui::Button(std::format("{}##save_book", Tr("common.save", "Save")).c_str(), buttonSize))
	{
		const std::string trimmedName = TrimWhitespace(m_nameBuffer.data());
		if (trimmedName.empty())
		{
			m_errorMessage = Tr("books.validation.name_required", "Book name is required.");
		}
		else
		{
			m_errorMessage.clear();
			m_isSubmitting = true;

			if (is_edit_mode && m_book.has_value())
			{
				tb::dto::UpdateBookCommand cmd{
					.guid = m_book->guid,
					.name = trimmedName,
					.description = std::string(m_descriptionBuffer.data())
				};

				GetBookStore().UpdateBook(
					cmd,
					[this, alive = m_alive](const tb::ui::BookStore::BookResult& result) {
						if (!*alive)
						{
							return;
						}
						OnBookEdit(result);
					}
				);
			}
			else
			{
				tb::dto::CreateBookCommand cmd{
					.name = trimmedName,
					.description = std::string(m_descriptionBuffer.data())
				};

				GetBookStore().CreateBook(
					cmd,
					[this, alive = m_alive](const tb::ui::BookStore::BookResult& result) {
						if (!*alive)
						{
							return;
						}
						OnBookCreate(result);
					}
				);
			}
		}
	}

	ImGui::SameLine();
	if (ImGui::Button(std::format("{}##cancel_book", Tr("common.cancel", "Cancel")).c_str(), buttonSize))
	{
		m_errorMessage.clear();
		if (is_edit_mode && m_openedFromView)
		{
			m_openedFromView = false;
			if (auto* bookData = GetData<tb::ui::BookViewData>())
			{
				bookData->view_mode = tb::ui::BookViewMode::View;
			}
		}
		else
		{
			Close();
		}
	}

	ImGui::EndDisabled();
}

void BooksView::FetchPage(std::uint32_t page, bool force_refresh)
{
	m_hasFetchedInitialPage = true;
	m_isLoadingList = true;
	m_currentPage = page;

	GetBookStore().GetPage(
		page,
		m_pageSize,
		[this, alive = m_alive, requestedPage = page](const tb::ui::BookStore::BookListResult& result) {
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
			m_books = result.data;

			auto& store = GetBookStore();
			m_hadTotalCount = store.HasTotalCount();
			m_lastKnownTotalCount = store.GetTotalCount();
		},
		m_activeSearchTerm,
		force_refresh
	);
}

void BooksView::LoadBookForDetail(const std::string& guid)
{
	m_bookLoadRequested = true;
	m_isLoadingBook = true;

	GetBookStore().GetBook(
		guid,
		[this, alive = m_alive](const tb::ui::BookStore::BookResult& result) {
			if (!*alive)
			{
				return;
			}

			m_isLoadingBook = false;
			if (result.error)
			{
				m_errorMessage = result.error_message;
				return;
			}

			m_errorMessage.clear();
			m_book = result.data;
			PopulateFormFromBook(*m_book);
		}
	);
}

void BooksView::PopulateFormFromBook(const tb::dto::Book& book)
{
	CopyToBuffer(book.name, m_nameBuffer);
	CopyToBuffer(book.description, m_descriptionBuffer);
}

void BooksView::OnBookCreate(const tb::ui::BookStore::BookResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	Close();
}

void BooksView::OnBookEdit(const tb::ui::BookStore::BookResult& result)
{
	m_isSubmitting = false;
	if (result.error)
	{
		m_errorMessage = result.error_message;
		return;
	}

	m_errorMessage.clear();
	m_book = result.data;

	if (m_openedFromView)
	{
		m_openedFromView = false;
		if (auto* bookData = GetData<tb::ui::BookViewData>())
		{
			bookData->view_mode = tb::ui::BookViewMode::View;
		}
	}
	else
	{
		Close();
	}
}

tb::ui::BookStore& BooksView::GetBookStore()
{
	return GetContext()->userStore.GetSubStore<tb::ui::BookStore>();
}

std::string BooksView::Tr(std::string_view key, std::string_view fallback) const
{
	if (GetContext() && GetContext()->i18n.HasKey(key))
	{
		return GetContext()->i18n.GetText(key);
	}
	return std::string(fallback);
}

} // ns tb::ui