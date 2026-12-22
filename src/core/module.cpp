#include <tb/core/module.hpp>

namespace tb::core
{

Module::Module(
	tb::core::ModuleId module_id,
	const tb::core::ModuleContext& context
)
	: m_context(context), m_moduleId(module_id)
{
	m_observerRegistry = m_context.event_bus.CreateObserverRegistry(module_id);
}

Module::~Module()
{
	for (auto& subModule : m_subModules)
	{
		subModule->OnDetach();
	}
	m_subModules.clear();
	OnDetach();
}

tb::core::ModuleId Module::GetModuleId() const
{
	return m_moduleId;
}

tb::core::ModuleContext& Module::GetModuleContext() const
{
	return m_moduleContext;
}

const std::shared_ptr<tb::core::ObserverRegistry>& Module::GetRegistry()
{
	return m_observerRegistry;
}

void Module::AddSubModule(std::unique_ptr<Module> sub_module)
{
	if (sub_module)
	{
		sub_module->OnAttach();
		m_subModules.emplace_back(std::move(sub_module));
	}
}

} // ns tb::core