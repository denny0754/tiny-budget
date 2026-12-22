#include <tb/core/message.hpp>

#include <memory>

namespace tb::core
{

Message::Message(std::uint8_t* buffer)
{
	if (buffer)
	{
		std::memcpy(m_rawBuffer, buffer, sizeof(buffer));
	}
}

Message::Message(const Message& message)
{
	std::memcpy(m_rawBuffer, message.m_rawBuffer, sizeof(message.m_rawBuffer));
}

std::uint8_t* Message::GetBuffer() const
{
	return m_rawBuffer;
}

}