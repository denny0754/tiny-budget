#ifndef TB_CORE_MODULE_CONTEXT_HPP
#define TB_CORE_MODULE_CONTEXT_HPP

#include <tb/core/event_bus.hpp>

namespace tb::core
{

struct ModuleContext
{

	tb::core::EventBus& event_bus;

}; // st ModuleContext

} // tb::core

#endif