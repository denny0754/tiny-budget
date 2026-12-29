#ifndef TB_CORE_MODULE_HPP
#define TB_CORE_MODULE_HPP

#include <tb/core/message.hpp>
#include <tb/core/module_context.hpp>
#include <tb/core/module_id.hpp>

#include <spdlog/spdlog.h>

#include <memory>
#include <vector>

namespace tb::core
{

class Module
{
public:

	Module(
		tb::core::ModuleId module_id,
		tb::core::ModuleContext& context
	);

	~Module();

	virtual void OnAttach() = 0;

	virtual void OnDetach() = 0;

	tb::core::ModuleId GetModuleId() const;

protected:
	tb::core::ModuleContext& GetModuleContext() const;

	const std::shared_ptr<tb::core::ObserverRegistry>& GetRegistry();

	void AddSubModule(std::unique_ptr<Module> sub_module);

	[[nodiscard]] const std::shared_ptr<spdlog::logger>& GetLogger() const;

private:
	tb::core::ModuleContext m_moduleContext;

	std::shared_ptr<tb::core::ObserverRegistry> m_observerRegistry;

	std::vector<std::unique_ptr<Module>> m_subModules;

	tb::core::ModuleId m_moduleId;
}; // cl Module

} // ns tb::core

#endif