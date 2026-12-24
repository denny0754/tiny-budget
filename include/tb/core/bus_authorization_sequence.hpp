#ifndef TB_CORE_BUS_AUTHORIZATION_SEQUENCE_HPP
#define TB_CORE_BUS_AUTHORIZATION_SEQUENCE_HPP

#include <tb/core/bus_queue_list.hpp>
#include <tb/core/module_id.hpp>

#include <initializer_list>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace tb::core
{

static const std::unordered_map<tb::core::ModuleId, std::vector<std::string>> kAuthorizationSequence =
{
{
	tb::core::ModuleId::System,
	{
		tb::core::qmcs::kSysStop,
		tb::core::qmcs::kSysRestart,
		tb::core::qmcs::kSysRestartModule
	}
},
{
	tb::core::ModuleId::DatabaseModule,
	{

	}
},
{
	tb::core::ModuleId::IdentityModule,
	{
		// Commands that Identity Module can send
		tb::core::qmcs::kDbIdnResultData,
		tb::core::qmcs::kDbIdnResultCount,

		// Commands that Identity Module can receive
		tb::core::qmcs::kDbIdnRead,
		tb::core::qmcs::kDbIdnWrite,
		tb::core::qmcs::kDbIdnQuery,
		tb::core::qmcs::kDbIdnInsert,
	}
}
};


constexpr bool CheckModuleAuthorization(tb::core::ModuleId source_module, const std::string& command)
{
	// Authorization Checks:
	//	1. ModuleId must be in the authorization sequence. If not, do not register the observer.
	//	2. ModuleId must have the Queue authorized to be registered. If not, do not register the observer.
	//	3. ModuleId is authorized. Register the observer and return true.
	if (tb::core::kAuthorizationSequence.find(source_module) != tb::core::kAuthorizationSequence.end())
	{
		auto authorizedQueue = std::ranges::find_if(
			tb::core::kAuthorizationSequence.at(source_module),
			[requestQueue = command](const std::string& authorizedQueue) -> bool
			{
				return requestQueue == authorizedQueue;
			}
		);
		if (authorizedQueue == tb::core::kAuthorizationSequence.at(source_module).end())
		{
			return false;
		}
	}
	else
	{
		return false;
	}
	return false;
}

} // ns tb::core

#endif