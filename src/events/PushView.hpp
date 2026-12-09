#ifndef TB_EVENTS_PUSH_GLOBAL_VIEW_HPP
#define TB_EVENTS_PUSH_GLOBAL_VIEW_HPP

#include "events/Event.hpp"
#include "ui/views/GenericView.hpp"
#include "ui/ViewData.hpp"
#include "ui/ViewContext.hpp"

#include <functional>
#include <memory>

namespace tb::events
{

struct PushView : public tb::events::Event
{
	using ViewFactory = std::function<std::unique_ptr<tb::ui::GenericView>(
		std::unique_ptr<tb::ui::ViewContext>,
		std::unique_ptr<tb::ui::ViewData>
	)>;

	explicit PushView(ViewFactory factory, std::unique_ptr<tb::ui::ViewData> data = nullptr)
		: m_factory(std::move(factory))
		, m_data(std::move(data))
	{

	}

	std::unique_ptr<tb::ui::GenericView> CreateView(
		std::unique_ptr<tb::ui::ViewContext> context
	) const
	{
		if (m_factory)
		{
			return m_factory(std::move(context), std::move(m_data));
		}
		return nullptr;
	}

	const char* GetName() override
	{
		return "PushViewEvent";
	}

private:
	PushView::ViewFactory m_factory;

	mutable std::unique_ptr<tb::ui::ViewData> m_data;
}; // cl PushGlobalViewEvent

} // ns tb::events

#define TB_CREATE_PUSH_VIEW_EVENT_CMD(DispatcherClass, ViewClass, ViewDataPtr)	\
DispatcherClass->Push<tb::events::PushView>(						\
	[](																\
	std::unique_ptr<tb::ui::ViewContext> context,					\
	std::unique_ptr<tb::ui::ViewData> data							\
	) -> std::unique_ptr<tb::ui::GenericView>						\
	{																\
		return std::make_unique<ViewClass>(							\
			std::move(context),										\
			std::move(data)											\
		);															\
	}, ViewDataPtr)

#endif