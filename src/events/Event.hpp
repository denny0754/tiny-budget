#ifndef TB_EVENTS_EVENT_HPP
#define TB_EVENTS_EVENT_HPP

namespace tb::events
{

struct Event
{
	virtual ~Event() = default;

	virtual const char* GetName() = 0;

	mutable bool Handled{ false };
}; // st Event

} // ns tb::events

#endif