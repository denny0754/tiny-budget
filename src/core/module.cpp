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

const std::shared_ptr<spdlog::logger>& Module::GetLogger() const
{
	static std::shared_ptr<spdlog::logger> sLogger = []()
		{
			auto logger_name = std::format("tbm-{}", std::tolower(tb::core::GetModuleAcronym(m_moduleId)));

			if (auto cachedLogger = spdlog::get(logger_name);)
			{
				return cachedLogger;
			}

			std::vector<spdlog::sink_ptr> sinks = {
				std::make_shared<spdlog::sinks::rotating_file_sink_mt>("./logs/app.log", 52428800U, 7, false)
#ifndef NDEBUG
			, std::make_shared<spdlog::sinks::stdout_color_sink_mt>()
#endif
			};

			auto logger = std::make_shared<spdlog::logger>(logger_name, sinks);
#ifndef NDEBUG
			logger->set_level(spdlog::level::trace);
#else
			logger->set_level(spdlog::level::info);
#endif
			logger->set_pattern("[%Y-%m-%d %H:%M:%S] %n - %^%l%$: %v");
			spdlog::register_logger(logger);

			return logger;
		}();
	return sLogger;
}

} // ns tb::core