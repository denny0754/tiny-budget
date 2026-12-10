#ifndef TB_EVENTS_SIGNED_OUT_HPP
#define TB_EVENTS_SIGNED_OUT_HPP

#include "events/Event.hpp"

#include <string>

namespace tb::events
{

struct SignedOut : public tb::events::Event
{
	explicit SignedOut(const std::string& identity_guid)
		: m_identityGuid(identity_guid)
	{

	}

	const std::string& GetIdentityGuid() const
	{
		return m_identityGuid;
	}

	const char* GetName() override
	{
		return "SignedOutEvent";
	}

private:
	std::string m_identityGuid;
}; // st SignedOut

} // ns tb::events

#endif