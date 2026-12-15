#ifndef TB_UI_VIEWS_SETTINGS_VIEW_HPP
#define TB_UI_VIEWS_SETTINGS_VIEW_HPP

#include "ui/SettingsViewData.hpp"
#include "ui/views/GenericView.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace tb::ui
{

class SettingsView : public tb::ui::GenericView
{
public:
	SettingsView(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> data
	);

	~SettingsView() override = default;

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	void RenderGeneralTab();
	void RenderAboutTab();

	std::string Tr(std::string_view key, std::string_view fallback) const;

	std::vector<std::string> m_availableLanguages;
	bool m_languagesLoaded{ false };
	bool m_copiedGithubUrl{ false };
	std::string m_errorMessage;
}; // cl SettingsView

} // ns tb::ui

#endif