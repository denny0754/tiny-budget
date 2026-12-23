#ifndef TB_CORE_MESSAGE_HPP
#define TB_CORE_MESSAGE_HPP

#include <tb/core/module_id.hpp>

#include <cstdint>
#include <glaze/glaze.hpp>
#include <string>

namespace tb::core
{

class Message
{
public:
	Message(tb::core::ModuleId module_id, const std::string& buffer);

	Message(const Message& message);

	[[nodiscard]] const std::string& GetBuffer() const;

	tb::core::ModuleId GetSourceModuleId() const;

private:
	std::string m_buffer;

	tb::core::ModuleId m_moduleId;

}; // cl Message

} // ns tb

#endif