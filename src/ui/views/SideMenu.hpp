#ifndef TB_UI_VIEWS_SIDE_MENU_HPP
#define TB_UI_VIEWS_SIDE_MENU_HPP

#include "ui/views/GenericView.hpp"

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
}; // cl SideMenu

} // ns tb::ui

#endif