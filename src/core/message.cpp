#include <tb/core/message.hpp>

#include <memory>

namespace tb::core
{

Message::Message(
	tb::core::ModuleId module_id,
	const std::string& buffer
)
	: m_buffer(buffer)
	, m_moduleId(module_id)
{

}

Message::Message(const Message& message)
{
	m_buffer = message.m_buffer;
}

const std::string& Message::GetBuffer() const
{
	return m_buffer;
}

tb::core::ModuleId Message::GetSourceModuleId() const
{
	return m_moduleId;
}

}