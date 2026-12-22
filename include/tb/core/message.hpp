#ifndef TB_CORE_MESSAGE_HPP
#define TB_CORE_MESSAGE_HPP

#include <cstdint>

namespace tb::core
{

class Message
{
public:
	Message(std::uint8_t* buffer);

	Message(const Message& message);

	[[nodiscard]] std::uint8_t* GetBuffer() const;

private:
	std::uint8_t* m_rawBuffer{ nullptr };

}; // cl Message

} // ns tb

#endif