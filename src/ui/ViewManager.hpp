#ifndef TB_UI_VIEW_MANAGER_HPP
#define TB_UI_VIEW_MANAGER_HPP

#include "events/Dispatcher.hpp"
#include "events/PushView.hpp"
#include "ui/WindowContext.hpp"
#include "ui/stores/SystemStore.hpp"
#include "ui/stores/UserStore.hpp"
#include "ui/styles/ThemeManager.hpp"
#include "ui/views/GenericView.hpp"

#include <GLFW/glfw3.h>

#include <memory>
#include <vector>

namespace tb::ui
{

class ViewManager
{
public:
	ViewManager(
		tb::ui::SystemStore& sys_store, tb::ui::UserStore& usr_store,
		tb::events::Dispatcher& dispatcher,
		tb::utils::i18n& i18n,
		const tb::ui::WindowContext& window_context = { 1280, 720, "Tiny-Budget" }
	);

	bool ShouldClose() const;

	void PollEvents();

	void Update();

	void Render();

	void Close();

	void Reset();

	~ViewManager();

private:

	void OnPushView(const tb::events::PushView& event);

private:
	std::unique_ptr<tb::ui::ThemeManager> m_themeManager;

	GLFWwindow* m_nativeWindow;

	tb::utils::i18n& m_i18n;
	tb::ui::SystemStore& m_systemStore;
	tb::ui::UserStore& m_userStore;

	tb::events::Dispatcher& m_eventDispatcher;

	std::vector<std::unique_ptr<tb::ui::GenericView>> m_globalViews;
	std::vector<std::unique_ptr<tb::ui::GenericView>> m_userViews;

	bool m_shouldClose;
};

} // ns tb::ui

#endif