#include <tb/core/message.hpp>

#include <boost/uuid.hpp>

#include <memory>

namespace tb::core
{

Message::Message(
	tb::core::ModuleId module_id,
	const std::string& buffer,
	std::optional<std::string> correlation_id
)
	: m_buffer(buffer)
	, m_moduleId(module_id)
{
	static thread_local boost::uuids::random_generator gen;

	m_correlationId = correlation_id.value_or(boost::uuids::to_string(gen()));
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

const std::string& Message::GetCorrelationId() const
{
	return m_correlationId;
}

}