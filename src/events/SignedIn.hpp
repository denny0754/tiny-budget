#ifndef TB_EVENTS_SIGNED_IN_HPP
#define TB_EVENTS_SIGNED_IN_HPP

#include "events/Event.hpp"

#include <string>

namespace tb::events
{

struct SignedIn : public tb::events::Event
{
	explicit SignedIn(const std::string& identity_guid)
		: m_identityGuid(identity_guid)
	{

	}

	const std::string& GetIdentityGuid() const
	{
		return m_identityGuid;
	}

	const char* GetName() override
	{
		return "SignedInEvent";
	}

private:
	std::string m_identityGuid;
}; // st SignedIn

} // ns tb::events

#endif