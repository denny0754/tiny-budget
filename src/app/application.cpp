#include <tb/app/application.hpp>
#include <tb/core/bus_queue_list.hpp>

#include <functional>

namespace tb::app
{

Application::Application()
	: m_eventBus(tb::core::EventBus())
{
	m_observerReg = m_eventBus.CreateObserverRegistry(tb::core::ModuleId::System);

	m_observerReg->RegisterObserver(
		tb::core::qmcs::kTbmAppRequestApplicationStop,
		std::bind_front(&Application::OnRequestApplicationStop, this)
	);
}

void Application::Start()
{

}

void Application::OnRequestApplicationStop(const tb::core::Message& message)
{

}

} // ns tb::app