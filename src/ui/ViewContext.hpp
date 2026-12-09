#ifndef TB_UI_VIEW_CONTEXT_HPP
#define TB_UI_VIEW_CONTEXT_HPP

#include "events/Dispatcher.hpp"
#include "ui/stores/UserStore.hpp"
#include "ui/stores/SystemStore.hpp"
#include "utils/i18n.hpp"

#include <memory>

namespace tb::ui
{

struct ViewContext
{
	std::unique_ptr<tb::events::ScopedDispatcher> eventDispatcher;
	tb::ui::SystemStore& systemStore;
	tb::ui::UserStore& userStore;
	tb::utils::i18n& i18n;
}; // st ViewContext

} // ns tb::ui

#endif