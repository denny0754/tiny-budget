#include "core/app/Application.hpp"

#include "events/PushView.hpp"
#include "events/SignedIn.hpp"
#include "ui/views/AuthForm.hpp"
#include "utils/Logger.hpp"

#include <thread>
#include <chrono>

namespace tb::core
{

Application::Application()
{
	TB_LOG_CORE_INF("Tiny-Budget application started.");

	m_i18n = std::make_unique<tb::utils::i18n>();
	TB_LOG_CORE_DBG("i18n instance created and initialized.");

	m_eventDispatcher = std::make_shared<tb::events::Dispatcher>();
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

	m_eventDispatcher->RegisterListener<tb::events::SignedIn>(TB_BIND_LISTENER(OnSignedIn));
}

void Application::Run()
{
	using clock = std::chrono::steady_clock;

	auto lastLogTime = clock::now();
	std::uint64_t frameCount = 0;

	while (!m_viewManager->ShouldClose())
	{

		m_viewManager->PollEvents();

		m_sysStore->Poll();
		m_usrStore->Poll();

		m_eventDispatcher->Dispatch();

		m_viewManager->Update();
		m_viewManager->Render();
		++frameCount;

		const auto now = clock::now();
		const std::chrono::duration<double> elapsed = now - lastLogTime;
		if (elapsed >= std::chrono::seconds(10))
		{
			const double fps = static_cast<double>(frameCount) / elapsed.count();
			TB_LOG_CORE_DBG("FPS: {}", fps);

			frameCount = 0;
			lastLogTime = now;
		}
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

void Application::OnSignedIn(const tb::events::SignedIn& event)
{
	m_dbWorker->InitializeUserSession(std::format("./data/{}.db", event.GetIdentityGuid()), "");
	event.Handled = true;
}

} // ns tb::core