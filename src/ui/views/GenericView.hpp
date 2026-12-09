#ifndef TB_UI_VIEWS_GENERIC_VIEW_HPP
#define TB_UI_VIEWS_GENERIC_VIEW_HPP

#include "ui/ViewContext.hpp"
#include "ui/ViewData.hpp"

#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>

namespace tb::ui
{

enum class LayerType
{
	Global,
	User,
	Unknown
}; // ec LayerType

class GenericView
{
public:
	GenericView(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> view_data
	)
		: m_context(std::move(context))
		, m_viewData(std::move(view_data))
	{
		static thread_local boost::uuids::random_generator gen;
		m_viewGuid = boost::uuids::to_string(gen());
	}

	virtual ~GenericView() = default;

	virtual void Render() = 0;

	virtual void Update() = 0;

	virtual tb::ui::LayerType GetLayerType() = 0;

	bool ShouldClose() const
	{
		return m_shouldClose;
	}

	void Close()
	{
		m_shouldClose = true;
	}	

	const std::unique_ptr<tb::ui::ViewData>& GetData() const noexcept
	{
		return m_viewData;
	}

	const std::string& GetViewGuid() const
	{
		return m_viewGuid;
	}

protected:
	const std::unique_ptr<tb::ui::ViewContext>& GetContext() const
	{
		return m_context;
	}

private:
	std::unique_ptr<tb::ui::ViewContext> m_context;
	std::unique_ptr<tb::ui::ViewData> m_viewData;

	bool m_shouldClose{ false };

	std::string m_viewGuid;
}; // cl GenericView

} // ns tb::ui

#endif