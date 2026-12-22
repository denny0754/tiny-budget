#ifndef TB_CORE_MODULE_ID_HPP
#define TB_CORE_MODULE_ID_HPP

namespace tb::core
{

enum class ModuleId
{
	System,
	// Database Modules & Sub Modules
	DatabaseModule,
	IdentityModule,

	SecurityModule
};

} // ns tb::core

#endif