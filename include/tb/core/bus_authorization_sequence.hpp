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

static const std::unordered_map<tb::core::ModuleId, std::vector<std::string>> kAuthorizationSequence = {
	{
		tb::core::ModuleId::System,
		{
			tb::core::qmcs::kTbmAppRequestApplicationStop
		}
	},
	{
		tb::core::ModuleId::DatabaseModule,
		{
			tb::core::qmcs::kTbmDbIdentityRead
		}
	}
};

} // ns tb::core

#endif