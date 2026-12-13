#ifndef TB_UI_VIEWS_SIDE_MENU_HPP
#define TB_UI_VIEWS_SIDE_MENU_HPP

#include "ui/views/GenericView.hpp"

#include <string>
#include <string_view>

namespace tb::ui
{
class SideMenu : public tb::ui::GenericView
{
public:
	SideMenu(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> view_data
	);

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	void RenderActiveBookCard();

	std::string Tr(std::string_view key, std::string_view fallback) const;
}; // cl SideMenu

} // ns tb::ui

#endif