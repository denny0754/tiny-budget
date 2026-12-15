#ifndef TB_UI_ACCOUNT_VIEW_DATA_HPP
#define TB_UI_ACCOUNT_VIEW_DATA_HPP

#include "ui/ViewData.hpp"

#include <optional>
#include <string>

namespace tb::ui
{

enum class AccountViewMode
{
	Create,
	List,
	View,
	Edit
}; // ec AccountViewMode

struct AccountViewData : public tb::ui::ViewData
{
	AccountViewData() = default;

	explicit AccountViewData(AccountViewMode mode, const std::optional<std::string>& account_guid = std::nullopt)
		: view_mode(mode)
		, account_guid(account_guid)
	{
	}

	AccountViewMode view_mode{ AccountViewMode::List };

	std::optional<std::string> account_guid{ std::nullopt };
}; // st AccountViewData

} // ns tb::ui

#endif