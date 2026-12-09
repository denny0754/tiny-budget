#include "core/app/Application.hpp"

#include "events/PushView.hpp"
#include "ui/views/AuthForm.hpp"
#include "utils/Logger.hpp"

namespace tb::core
{

Application::Application()
{
	TB_LOG_CORE_INF("Tiny-Budget application started.");

	m_i18n = std::make_unique<tb::utils::i18n>();
	TB_LOG_CORE_DBG("i18n instance created and initialized.");

	m_eventDispatcher = std::make_unique<tb::events::Dispatcher>();
	TB_LOG_CORE_DBG("Event Dispatcher instance created and initialized.");

	m_dbWorker = std::make_unique<tb::db::DatabaseWorker>();
	TB_LOG_CORE_DBG("Database Worker instance created and initialized.");
	m_dbWorker->InitializeSecuritySession("./data/security.db", "");
	TB_LOG_CORE_DBG("Security Database initialized.");
	m_dbWorker->Start();
	TB_LOG_CORE_DBG("Database Worker started on a new thread.");
		
	m_sysStore = std::make_unique<tb::ui::SystemStore>(*m_dbWorker);
	m_usrStore = std::make_unique<tb::ui::UserStore>(*m_dbWorker);
	TB_LOG_CORE_DBG("System & User stores instances created and initialized.");

	m_viewManager = std::make_unique<tb::ui::ViewManager>(*m_sysStore, *m_usrStore, *m_eventDispatcher, *m_i18n);
	TB_LOG_CORE_DBG("View Manager instance created and initialized.");

	BootstrapInitialView();
	TB_LOG_CORE_INF("Tiny-Budget application bootstrapped succesfully.");
}

void Application::Run()
{
	while (!m_viewManager->ShouldClose())
	{
		m_viewManager->PollEvents();

		m_sysStore->Poll();
		m_usrStore->Poll();

		m_eventDispatcher->Dispatch();

		m_viewManager->Update();
		m_viewManager->Render();
	}
}

Application::~Application()
{
	m_dbWorker->Stop();
}

void Application::BootstrapInitialView()
{
	TB_LOG_CORE_INF("Bootstrapping initial access views.");
	TB_CREATE_PUSH_VIEW_EVENT_CMD(m_eventDispatcher, tb::ui::AuthForm, nullptr);
}

} // ns tb::core