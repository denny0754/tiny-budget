#ifndef TB_UI_VIEWS_BOOKS_VIEW_HPP
#define TB_UI_VIEWS_BOOKS_VIEW_HPP

#include "ui/views/GenericView.hpp"
#include "ui/BookViewData.hpp"
#include "ui/stores/BookStore.hpp"

namespace tb::ui
{

class BooksView : public tb::ui::GenericView
{
public:
	BooksView(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> data
	);

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	void RenderListMode();

	void RenderViewMode();

	void RenderEditMode();

	void RenderCreateMode();

	void OnBookCreate(const tb::ui::BookStore::BookResult& result);

	void OnBookEdit(const tb::ui::BookStore::BookResult& result);

	std::array<char, 100> m_cNameBuf{};
	std::array<char, 300> m_cDescBuf{};
	std::string m_errorMessage{};
	std::string m_cachedLanguage{};
	std::string m_createWindowTitle{};
	bool m_isProcessing{ false };
}; // cl BooksView

} // ns tb::ui

#endif