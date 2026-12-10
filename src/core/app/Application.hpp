#ifndef TB_CORE_APP_APPLICATION_HPP
#define TB_CORE_APP_APPLICATION_HPP

#include "core/db/DatabaseWorker.hpp"
#include "ui/stores/SystemStore.hpp"
#include "ui/stores/UserStore.hpp"
#include "ui/ViewManager.hpp"
#include "events/Dispatcher.hpp"
#include "utils/i18n.hpp"
#include "events/SignedIn.hpp"
#include "events/SignedOut.hpp"

#include <memory>

namespace tb::core
{

class Application
{
public:
	Application();

	void Run();

	~Application();

private:
	void BootstrapInitialView();
	
	void OnSignedIn(const tb::events::SignedIn& event);

	void OnSignedOut(const tb::events::SignedOut& event);

private:
	std::unique_ptr<tb::ui::SystemStore> m_sysStore;
	std::unique_ptr<tb::ui::UserStore> m_usrStore;

	std::unique_ptr<tb::db::DatabaseWorker> m_dbWorker;

	std::unique_ptr<tb::ui::ViewManager> m_viewManager;

	std::shared_ptr<tb::events::Dispatcher> m_eventDispatcher;

	std::unique_ptr<tb::utils::i18n> m_i18n;
}; // cl Application

} // ns tb::core

#endif