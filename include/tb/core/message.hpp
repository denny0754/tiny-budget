#ifndef TB_CORE_MESSAGE_HPP
#define TB_CORE_MESSAGE_HPP

#include <tb/core/module_id.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace tb::core
{

class Message
{
public:
	Message(tb::core::ModuleId module_id, const std::string& buffer, std::optional<std::string> correlation_id = std::nullopt);

	Message(const Message& message);

	[[nodiscard]] const std::string& GetBuffer() const;

	tb::core::ModuleId GetSourceModuleId() const;

	[[nodiscard]] const std::string& GetCorrelationId() const;

private:
	std::string m_buffer;

	tb::core::ModuleId m_moduleId;

	std::string m_correlationId;

}; // cl Message

} // ns tb

#endif