#ifndef TB_UI_PARTNER_VIEW_DATA_HPP
#define TB_UI_PARTNER_VIEW_DATA_HPP

#include "ui/ViewData.hpp"

#include <optional>
#include <string>

namespace tb::ui
{

enum class PartnerViewMode
{
	Create,
	List,
	View,
	Edit
}; // ec PartnerViewMode

struct PartnerViewData : public tb::ui::ViewData
{
	PartnerViewData() = default;

	explicit PartnerViewData(PartnerViewMode mode, const std::optional<std::string>& partner_guid = std::nullopt)
		: view_mode(mode)
		, partner_guid(partner_guid)
	{
	}

	PartnerViewMode view_mode{ PartnerViewMode::List };

	std::optional<std::string> partner_guid{ std::nullopt };
}; // st PartnerViewData

} // ns tb::ui

#endif