#ifndef TB_UI_TRANSACTION_VIEW_DATA_HPP
#define TB_UI_TRANSACTION_VIEW_DATA_HPP

#include "ui/ViewData.hpp"

#include <optional>
#include <string>

namespace tb::ui
{

enum class TransactionViewMode
{
	Create,
	List,
	View,
	Edit
}; // ec TransactionViewMode

struct TransactionViewData : public tb::ui::ViewData
{
	TransactionViewData() = default;

	explicit TransactionViewData(
		TransactionViewMode mode,
		const std::optional<std::string>& transaction_guid = std::nullopt
	)
		: view_mode(mode)
		, transaction_guid(transaction_guid)
	{
	}

	TransactionViewMode view_mode{ TransactionViewMode::List };

	std::optional<std::string> transaction_guid{ std::nullopt };
}; // st TransactionViewData

} // ns tb::ui

#endif