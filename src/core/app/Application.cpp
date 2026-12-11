#include "core/app/Application.hpp"

#include "events/PushView.hpp"
#include "events/SignedIn.hpp"
#include "ui/views/AuthForm.hpp"
#include "ui/views/SideMenu.hpp"
#include "utils/Logger.hpp"

#ifndef NDEBUG
#include "ui/stores/AuthStore.hpp"
#endif

#include <thread>
#include <chrono>

namespace tb::core
{

Application::Application()
{
	//IMPORTANT: TinyBudget currently relies on hard-coded paths and configuration.
	//			 In the future, a JSON configuration will be used to load general
	//			 application settings as well as cached data(e.g.: last email signed-in).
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

	m_eventDispatcher->RegisterListener<tb::events::SignedIn>(TB_BIND_LISTENER(OnSignedIn));
	m_eventDispatcher->RegisterListener<tb::events::SignedOut>(TB_BIND_LISTENER(OnSignedOut));

	BootstrapInitialView();
	TB_LOG_CORE_INF("Tiny-Budget application bootstrapped succesfully.");
}

void Application::Run()
{
#ifndef NDEBUG
	using clock = std::chrono::steady_clock;
	auto lastLogTime = clock::now();
	std::uint64_t frameCount = 0;
#endif

	while (!m_viewManager->ShouldClose())
	{

		m_viewManager->PollEvents();

		m_sysStore->Poll();
		m_usrStore->Poll();

		m_eventDispatcher->Dispatch();

		m_viewManager->Update();
		m_viewManager->Render();

#ifndef NDEBUG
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
#endif
	}
}

Application::~Application()
{
	m_dbWorker->Stop();
}

void Application::BootstrapInitialView()
{
#ifndef NDEBUG
	m_sysStore->GetSubStore<tb::ui::AuthStore>().SignIn(
		{
			"demo",
			"demo"
		}, [this](const tb::ui::AuthStore::SignInResult& result){
			TB_LOG_CORE_DBG("User signed-in succesfully.");
			m_eventDispatcher->Push<tb::events::SignedIn>(
				result.data.guid
			);
		}
	);
#else
	TB_LOG_CORE_INF("Bootstrapping initial access views.");
	TB_CREATE_PUSH_VIEW_EVENT_CMD(m_eventDispatcher, tb::ui::AuthForm, nullptr);
#endif
}

void Application::OnSignedIn(const tb::events::SignedIn& event)
{
	//OPTIMIZE: DatabaseWorker should manage the WHERE files are stored. Here, we should just
	//			give the initialization session the UUID of the user and the hex-key to decrypt
	//			the database(currently not being handled).
	m_dbWorker->InitializeUserSession(
		std::format("./data/{}.db", event.GetIdentityGuid()),
		"",
		[this](bool ready) {
			if (ready)
			{
				TB_CREATE_PUSH_VIEW_EVENT_CMD(m_eventDispatcher, tb::ui::SideMenu, nullptr);
			}
			else
			{
				TB_LOG_CORE_ERR("User database session failed to initialize.");
			}
		});
	event.Handled = true;
}

void Application::OnSignedOut(const tb::events::SignedOut& event)
{
	//NOTE: This logic is currently enough with some minor attention points for the future:
	//		*Store::Reset() should reset only data. User must be able to sign-in again after a logout.
	//		Duplicate SignedOut event(edge case): if it haver happens, it needs to be managed by making this event idempotent
	//		otherwise, two or more AuthForm views could theoretically be generated, N-1 of which will remain active, which could cause confusion.
	m_dbWorker->CloseUserSession();
	m_usrStore->Reset();
	m_sysStore->Reset();
	m_viewManager->Reset();
	TB_CREATE_PUSH_VIEW_EVENT_CMD(m_eventDispatcher, tb::ui::AuthForm, nullptr);
	event.Handled = true;
}

} // ns tb::core