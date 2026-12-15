#ifndef TB_UI_PRODUCT_VIEW_DATA_HPP
#define TB_UI_PRODUCT_VIEW_DATA_HPP

#include "ui/ViewData.hpp"

#include <optional>
#include <string>

namespace tb::ui
{

enum class ProductViewMode
{
	Create,
	List,
	View,
	Edit
}; // ec ProductViewMode

struct ProductViewData : public tb::ui::ViewData
{
	ProductViewData() = default;

	explicit ProductViewData(ProductViewMode mode, const std::optional<std::string>& product_guid = std::nullopt)
		: view_mode(mode)
		, product_guid(product_guid)
	{
	}

	ProductViewMode view_mode{ ProductViewMode::List };

	std::optional<std::string> product_guid{ std::nullopt };
}; // st ProductViewData

} // ns tb::ui

#endif