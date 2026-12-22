#ifndef TB_APP_APPLICATION_HPP
#define TB_APP_APPLICATION_HPP

#include <tb/core/event_bus.hpp>
#include <tb/core/message.hpp>
#include <tb/core/module.hpp>
#include <tb/core/observer_registry.hpp>

#include <cstdint>
#include <memory>

namespace tb::app
{

class Application
{
public:
	Application();

	void Start();

private:

	void OnRequestApplicationStop(const tb::core::Message& message);

	std::shared_ptr<tb::core::ObserverRegistry> m_observerReg;

	tb::core::EventBus m_eventBus;

}; // cl Application

} // ns tb::core

#endif