#include "ui/views/SideMenu.hpp"
#include "ui/stores/BookStore.hpp"
#include "utils/Logger.hpp"
#include "events/PushView.hpp"
#include "ui/views/BooksView.hpp"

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
    GetContext()->userStore.GetSubStore<tb::ui::BookStore>().FetchBooks();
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

        ImGui::TextDisabled("Books");
        ImGui::Separator();

        if (ImGui::Selectable("Create Book"))
        {
            //TODO: Add logic to open the Create Book dialog
            TB_CREATE_PUSH_VIEW_EVENT_CMD(GetContext()->eventDispatcher, tb::ui::BooksView, std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::Create, std::nullopt));
        }

        if (ImGui::Selectable("Books List"))
        {
            //TODO: Add logic to open/focus the Books List view
            TB_CREATE_PUSH_VIEW_EVENT_CMD(GetContext()->eventDispatcher, tb::ui::BooksView, std::make_unique<tb::ui::BookViewData>(tb::ui::BookViewMode::List, std::nullopt));
        }
    }
    ImGui::End();
}

void SideMenu::Update()
{
	//NOTE: No use for this method yet.
}

tb::ui::LayerType SideMenu::GetLayerType()
{
	return tb::ui::LayerType::Global;
}

}