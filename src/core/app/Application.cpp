#include "core/app/Application.hpp"

namespace tb::core
{

Application::Application()
{
	m_eventDispatcher = std::make_unique<tb::events::Dispatcher>();

	m_dbWorker = std::make_unique<tb::db::DatabaseWorker>();
	m_dbWorker->InitializeSecuritySession("./data/security.db", "");
	m_dbWorker->Start();

	m_sysStore = std::make_unique<tb::ui::SystemStore>(*m_dbWorker);
	m_usrStore = std::make_unique<tb::ui::UserStore>(*m_dbWorker);

	m_viewManager = std::make_unique<tb::ui::ViewManager>(*m_sysStore, *m_usrStore, *m_eventDispatcher);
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

} // ns tb::core