#ifndef TB_UI_VIEW_MANAGER_HPP
#define TB_UI_VIEW_MANAGER_HPP

#include "ui/stores/SystemStore.hpp"
#include "ui/stores/UserStore.hpp"
#include "ui/ViewContext.hpp"
#include "events/Dispatcher.hpp"

#include <glfw/glfw3.h>

#include <memory>

namespace tb::ui
{

class ViewManager
{
public:
	ViewManager(
		const tb::ui::SystemStore& sys_store, const tb::ui::UserStore& usr_store,
		tb::events::Dispatcher& dispatcher,
		const tb::ui::ViewContext& view_context = {1280, 720, "Tiny-Budget"}
	);

	bool ShouldClose();

	void PollEvents();

	void Update();

	void Render();

	void Close();

	~ViewManager();

private:
	GLFWwindow* m_nativeWindow;

	const tb::ui::SystemStore& m_systemStore;
	const tb::ui::UserStore& m_userStore;

	tb::events::Dispatcher& m_eventDispatcher;

	bool m_shouldClose;
};

} // ns tb::ui

#endif