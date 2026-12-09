#ifndef TB_UTILS_LOGGER_HPP
#define TB_UTILS_LOGGER_HPP

#include <memory>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/std.h>

namespace tb::utils
{

[[nodiscard]] const std::shared_ptr<spdlog::logger>& GetCoreLogger();

} // ns tb::utils

#define TB_LOG_CORE_CALL(lvl, ...)                                             \
	do                                                                         \
	{                                                                          \
		if (const auto& tb_logger_ = ::tb::utils::GetCoreLogger(); tb_logger_) \
		{                                                                      \
			SPDLOG_LOGGER_CALL(tb_logger_, lvl, __VA_ARGS__);                  \
		}                                                                      \
	} while (false)

#define TB_LOG_CORE_TRC(...) TB_LOG_CORE_CALL(::spdlog::level::trace, __VA_ARGS__)
#define TB_LOG_CORE_DBG(...) TB_LOG_CORE_CALL(::spdlog::level::debug, __VA_ARGS__)
#define TB_LOG_CORE_INF(...) TB_LOG_CORE_CALL(::spdlog::level::info, __VA_ARGS__)
#define TB_LOG_CORE_WRN(...) TB_LOG_CORE_CALL(::spdlog::level::warn, __VA_ARGS__)
#define TB_LOG_CORE_ERR(...) TB_LOG_CORE_CALL(::spdlog::level::err, __VA_ARGS__)
#define TB_LOG_CORE_CRT(...) TB_LOG_CORE_CALL(::spdlog::level::critical, __VA_ARGS__)


#endif