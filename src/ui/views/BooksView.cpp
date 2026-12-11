#include "ui/views/BooksView.hpp"
#include "ui/stores/BookStore.hpp"
#include "events/PushView.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include <imgui.h>

namespace tb::ui
{

BooksView::BooksView(
	std::unique_ptr<tb::ui::ViewContext> context,
	std::unique_ptr<tb::ui::ViewData> data
)
	: GenericView(std::move(context), std::move(data))
{
}

void BooksView::Update()
{
}

tb::ui::LayerType BooksView::GetLayerType()
{
	return tb::ui::LayerType::User;
}

void BooksView::Render()
{
	auto bookData = GetData<tb::ui::BookViewData>();
	if (!bookData)
	{
		TB_LOG_CORE_CRT("Book data is null. Render is cancelled.");
		//IMPORTANT: If Book Data is ever null, we should show a
		//			 error modal popup to inform the user of an "Unknown" error and to report it.
		//			 For now, we can just log a critical error and close the window.
		Close();
	}

	switch (bookData->view_mode)
	{
		case tb::ui::BookViewMode::Create:
		{
			RenderCreateMode();
			break;
		}
		case tb::ui::BookViewMode::Edit:
		{
			RenderEditMode();
			break;
		}
		case tb::ui::BookViewMode::View:
		{
			RenderViewMode();
			break;
		}
		case tb::ui::BookViewMode::List:
		{
			RenderListMode();
			break;
		}
	}
}

void BooksView::RenderListMode()
{
	//TODO: Implement ListMode
}

void BooksView::RenderViewMode()
{
	//TODO: Implement ViewMode
}

void BooksView::RenderEditMode()
{
	//TODO: Implement EditMode
}

void BooksView::RenderCreateMode()
{
	ImGui::SetNextWindowSize(ImVec2(440.0f, 0.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(ImVec2(320.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));

	auto& i18n = GetContext()->i18n;
	const std::string windowTitle = std::format("{}###{}", i18n.GetText("book.create.title"), GetViewGuid());

	if (ImGui::Begin(windowTitle.c_str(), nullptr, ImGuiWindowFlags_NoCollapse))
	{
		// Name
		ImGui::TextUnformatted(i18n.GetText("book.create.fields.name").c_str());
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputText("##BookName", m_cNameBuf.data(), m_cNameBuf.size());

		ImGui::Spacing();

		// Description
		ImGui::TextUnformatted(i18n.GetText("book.create.fields.description").c_str());
		ImGui::InputTextMultiline(
			"##BookDescription",
			m_cDescBuf.data(),
			m_cDescBuf.size(),
			ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 4.0f)
		);

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		// Right-aligned footer buttons using active style metrics
		const auto& createLabel = i18n.GetText("book.create.create_action");
		const auto& cancelLabel = i18n.GetText("book.create.cancel_action");

		const float padX = ImGui::GetStyle().FramePadding.x * 2.0f;
		const float minButtonWidth = 80.0f;
		const float cancelWidth = std::max(minButtonWidth, ImGui::CalcTextSize(cancelLabel.c_str()).x + padX);
		const float createWidth = std::max(minButtonWidth, ImGui::CalcTextSize(createLabel.c_str()).x + padX);
		const float totalWidth = cancelWidth + createWidth + ImGui::GetStyle().ItemSpacing.x;

		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - totalWidth));

		if (ImGui::Button(cancelLabel.c_str(), ImVec2(cancelWidth, 0.0f)))
		{
			Close();
		}

		ImGui::SameLine();

		const bool isNameEmpty = (m_cNameBuf[0] == '\0');
		ImGui::BeginDisabled(isNameEmpty);
		if (ImGui::Button(createLabel.c_str(), ImVec2(createWidth, 0.0f)))
		{
			TB_LOG_CORE_TRC("Create book clicked.");
			// TODO: Implement creation logic
			GetContext()->userStore.GetSubStore<tb::ui::BookStore>().CreateBook(
				tb::dto::CreateBookCommand(std::string(m_cNameBuf.data()), std::string(m_cDescBuf.data())),
				std::bind_front(&BooksView::OnBookCreate, this)
			);
		}
		ImGui::EndDisabled();
	}
	ImGui::End();
}

void BooksView::OnBookCreate(const tb::ui::BookStore::BookResult& result)
{
	if (result.error)
	{
		TB_LOG_CORE_ERR("An error occured while trying to create a Book.");
		TB_LOG_CORE_ERR(result.error_message);
		m_errorMessage = result.error_message;
	}
	else
	{
		TB_LOG_CORE_DBG("Book created succesfully.");
		//TODO: Push event of type "MakeBookDirty"
		//		For now, we just do it manually by calling FetchBooks and thus saving all books
		//		memory. In the future, this needs to be managed by chaching the book.
		GetContext()->userStore.GetSubStore<tb::ui::BookStore>().FetchBooks();
		Close();
	}
	m_isProcessing = false;
}

void BooksView::OnBookEdit(const tb::ui::BookStore::BookResult& result)
{

}

} // ns tb::ui