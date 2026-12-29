#ifndef TB_CORE_MODULE_ID_HPP
#define TB_CORE_MODULE_ID_HPP

#include <string>

namespace tb::core
{

enum class ModuleId
{
	System,				// TBM-SYS
	// Database Modules & Sub Modules
	DatabaseModule,		// TBM-DB
	IdentityModule,		// TBM-IDN

	SecurityModule		// TBM-SEC
};


constexpr const char* GetModuleAcronym(tb::core::ModuleId module_id)
{
	switch (module_id)
	{
	case tb::core::ModuleId::System: return "SYS";
		break;
	case tb::core::ModuleId::DatabaseModule: return "DB";
		break;
	case tb::core::ModuleId::IdentityModule: return "IDN";
		break;
	case tb::core::ModuleId::SecurityModule: return "SEC";
		break;
	}
	return "unknown";
}

} // ns tb::core

#endif