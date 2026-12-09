#include "utils/Logger.hpp"

#include <vector>

#include <spdlog/sinks/rotating_file_sink.h>
#ifndef NDEBUG
#include <spdlog/sinks/stdout_color_sinks.h>
#endif

namespace tb::utils
{

[[nodiscard]] const std::shared_ptr<spdlog::logger>& GetCoreLogger()
{
	static const std::shared_ptr<spdlog::logger> s_logger = []()
		{
			if (auto existing = spdlog::get("app.core"))
			{
				return existing;
			}

			std::vector<spdlog::sink_ptr> sinks = {
				std::make_shared<spdlog::sinks::rotating_file_sink_mt>("./logs/app.core.log", 52428800U, 7, false)
#ifndef NDEBUG
			, std::make_shared<spdlog::sinks::stdout_color_sink_mt>()
#endif
			};

			auto logger = std::make_shared<spdlog::logger>("app.core", sinks.begin(), sinks.end());
#ifndef NDEBUG
			logger->set_level(spdlog::level::trace);
#else
			logger->set_level(spdlog::level::info);
#endif
			logger->set_pattern("[%Y-%m-%d %H:%M:%S] %n - %^%l%$: %v");
			spdlog::register_logger(logger);

			return logger;
		}();

	return s_logger;
}

} // ns tb::utils