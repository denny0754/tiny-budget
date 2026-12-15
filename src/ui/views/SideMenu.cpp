#include "events/PushView.hpp"
#include "ui/stores/AccountStore.hpp"
#include "ui/stores/AccountTypeStore.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/stores/PartnerStore.hpp"
#include "ui/stores/ProductStore.hpp"
#include "ui/stores/TransactionStore.hpp"
#include "ui/views/AccountsView.hpp"
#include "ui/views/BooksView.hpp"
#include "ui/views/PartnersView.hpp"
#include "ui/views/ProductsView.hpp"
#include "ui/views/SettingsView.hpp"
#include "ui/views/SideMenu.hpp"
#include "ui/views/TransactionsView.hpp"
#include "utils/Logger.hpp"

#include <format>
#include <optional>
#include <string>
#include <string_view>

#include <imgui.h>

namespace tb::ui
{

SideMenu::SideMenu(
	std::unique_ptr<tb::ui::ViewContext> context,
	std::unique_ptr<tb::ui::ViewData> view_data
)
	: tb::ui::GenericView(
		std::move(context),
		std::move(view_data)
	)
{
	GetContext()->userStore.GetSubStore<tb::ui::BookStore>();
	GetContext()->userStore.GetSubStore<tb::ui::AccountTypeStore>();
	GetContext()->userStore.GetSubStore<tb::ui::AccountStore>();
	GetContext()->userStore.GetSubStore<tb::ui::PartnerStore>();
	GetContext()->userStore.GetSubStore<tb::ui::ProductStore>();
	GetContext()->userStore.GetSubStore<tb::ui::TransactionStore>();
}

void SideMenu::Render()
{
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	const float sidebarWidth = 240.0f;

	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(ImVec2(sidebarWidth, viewport->WorkSize.y));

	ImGuiWindowFlags sidebarFlags = ImGuiWindowFlags_NoDecoration |
		ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoBringToFrontOnFocus;

	if (ImGui::Begin("SidebarNav", nullptr, sidebarFlags))
	{
		ImGui::TextUnformatted("Tiny Budget");
		ImGui::Separator();
		ImGui::Spacing();

		RenderActiveBookCard();

		ImGui::Spacing();
		ImGui::TextDisabled("%s", Tr("books.section.title", "Books").c_str());
		ImGui::Separator();

		if (ImGui::Selectable(Tr("books.menu.create", "Create Book").c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::BooksView,
				std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::Create, std::nullopt)
			);
		}

		if (ImGui::Selectable(Tr("books.menu.list", "Books List").c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::BooksView,
				std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::List, std::nullopt)
			);
		}

		const bool hasActiveBook = GetContext()->userStore.GetSubStore<tb::ui::BookStore>().HasActiveBook();

		ImGui::Spacing();
		ImGui::TextDisabled("%s", Tr("accounts.section.title", "Accounts").c_str());
		ImGui::Separator();

		ImGui::BeginDisabled(!hasActiveBook);
		if (ImGui::Selectable(Tr("accounts.menu.list", "Accounts List").c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::AccountsView,
				std::make_unique<tb::ui::AccountViewData>(tb::ui::AccountViewMode::List, std::nullopt)
			);
		}
		ImGui::EndDisabled();

		ImGui::Spacing();
		ImGui::TextDisabled("%s", Tr("partners.section.title", "Partners").c_str());
		ImGui::Separator();

		ImGui::BeginDisabled(!hasActiveBook);
		if (ImGui::Selectable(Tr("partners.menu.list", "Partners List").c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::PartnersView,
				std::make_unique<tb::ui::PartnerViewData>(tb::ui::PartnerViewMode::List, std::nullopt)
			);
		}
		ImGui::EndDisabled();

		ImGui::Spacing();
		ImGui::TextDisabled("%s", Tr("products.section.title", "Products").c_str());
		ImGui::Separator();

		ImGui::BeginDisabled(!hasActiveBook);
		if (ImGui::Selectable(Tr("products.menu.list", "Product List").c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::ProductsView,
				std::make_unique<tb::ui::ProductViewData>(tb::ui::ProductViewMode::List, std::nullopt)
			);
		}
		ImGui::EndDisabled();

		ImGui::Spacing();
		ImGui::TextDisabled("%s", Tr("transactions.section.title", "Transactions").c_str());
		ImGui::Separator();

		ImGui::BeginDisabled(!hasActiveBook);
		if (ImGui::Selectable(Tr("transactions.menu.list", "Transactions List").c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::TransactionsView,
				std::make_unique<tb::ui::TransactionViewData>(tb::ui::TransactionViewMode::List, std::nullopt)
			);
		}
		ImGui::EndDisabled();

		ImGui::Spacing();
		ImGui::TextDisabled("%s", Tr("settings.section.title", "Settings").c_str());
		ImGui::Separator();

		if (ImGui::Selectable(Tr("settings.menu.open", "Settings").c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::SettingsView,
				std::make_unique<tb::ui::SettingsViewData>()
			);
		}
	}
	ImGui::End();
}

void SideMenu::RenderActiveBookCard()
{
	auto& bookStore = GetContext()->userStore.GetSubStore<tb::ui::BookStore>();
	const auto& activeBook = bookStore.GetActiveBook();

	const float cardWidth = ImGui::GetContentRegionAvail().x;
	const float padX = 8.0f;
	const float padY = 6.0f;
	const ImVec2 cardMin = ImGui::GetCursorScreenPos();

	// Split draw channels so the card background and border render behind the grouped content.
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	drawList->ChannelsSplit(2);
	drawList->ChannelsSetCurrent(1);

	ImGui::BeginGroup();
	ImGui::Dummy(ImVec2(cardWidth, padY));
	ImGui::SetCursorScreenPos(ImVec2(cardMin.x + padX, ImGui::GetCursorScreenPos().y));

	ImGui::BeginGroup();
	ImGui::PushTextWrapPos(cardMin.x + cardWidth - padX);

	const float radius = 4.5f;
	const float lineHeight = ImGui::GetTextLineHeight();
	const ImVec2 dotPos = ImGui::GetCursorScreenPos();
	const ImVec2 dotCenter(dotPos.x + radius, dotPos.y + lineHeight * 0.5f);
	const ImU32 dotColor = activeBook.has_value()
		? IM_COL32(46, 204, 113, 255)
		: IM_COL32(130, 130, 130, 255);

	drawList->AddCircleFilled(dotCenter, radius, dotColor);
	ImGui::Dummy(ImVec2(radius * 2.0f, lineHeight));
	ImGui::SameLine(0.0f, 6.0f);
	ImGui::TextDisabled("%s", Tr("books.sidebar.active_book", "Active Book").c_str());

	if (activeBook.has_value())
	{
		ImGui::Spacing();
		ImGui::TextWrapped("%s", activeBook->name.c_str());

		if (!activeBook->description.empty())
		{
			std::string preview = activeBook->description;
			if (preview.size() > 72)
			{
				preview.resize(69);
				preview += "...";
			}
			ImGui::TextDisabled("%s", preview.c_str());
		}

		ImGui::Spacing();
		if (ImGui::SmallButton(std::format("{}##active_book_view", Tr("common.view", "View")).c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::BooksView,
				std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::View, activeBook->guid)
			);
		}

		ImGui::SameLine();
		if (ImGui::SmallButton(std::format("{}##active_book_close", Tr("common.close", "Close")).c_str()))
		{
			bookStore.ClearActiveBook();
		}
	}
	else
	{
		ImGui::Spacing();
		ImGui::TextDisabled("%s", Tr("books.sidebar.no_active_book", "No book opened").c_str());
		ImGui::Spacing();
		if (ImGui::SmallButton(std::format("{}##select_active_book", Tr("books.sidebar.open_list", "Choose Book...")).c_str()))
		{
			TB_CREATE_PUSH_VIEW_EVENT_CMD(
				GetContext()->eventDispatcher,
				tb::ui::BooksView,
				std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::List, std::nullopt)
			);
		}
	}

	ImGui::PopTextWrapPos();
	ImGui::EndGroup();

	ImGui::Dummy(ImVec2(cardWidth, padY));
	ImGui::EndGroup();

	const ImVec2 cardMax(cardMin.x + cardWidth, ImGui::GetItemRectMax().y);

	drawList->ChannelsSetCurrent(0);
	drawList->AddRectFilled(cardMin, cardMax, ImGui::GetColorU32(ImGuiCol_FrameBg), 4.0f);
	drawList->AddRect(cardMin, cardMax, ImGui::GetColorU32(ImGuiCol_Border), 4.0f);
	drawList->ChannelsMerge();
}

void SideMenu::Update()
{
	//NOTE: No use for this method yet.
}

tb::ui::LayerType SideMenu::GetLayerType()
{
	return tb::ui::LayerType::Global;
}

std::string SideMenu::Tr(std::string_view key, std::string_view fallback) const
{
	if (GetContext() && GetContext()->i18n.HasKey(key))
	{
		return GetContext()->i18n.GetText(key);
	}
	return std::string(fallback);
}

} // ns tb::ui