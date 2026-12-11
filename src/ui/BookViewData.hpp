#ifndef TB_UI_BOOK_VIEW_DATA_HPP
#define TB_UI_BOOK_VIEW_DATA_HPP

#include "ui/ViewData.hpp"
#include "core/models/dto/Book.hpp"

#include <optional>

namespace tb::ui
{

enum class BookViewMode
{
	Create,
	List,
	View,
	Edit
}; // ec BookViewMode

struct BookViewData : public tb::ui::ViewData
{
	BookViewData() = default;

	explicit BookViewData(BookViewMode mode, const std::optional<std::string>& book_guid = std::nullopt)
		: view_mode(mode)
		, book_guid(book_guid)

	{

	}

	BookViewMode view_mode;

	std::optional<std::string> book_guid{ std::nullopt };
}; // st BookViewData

} // ns tb::ui

#endif