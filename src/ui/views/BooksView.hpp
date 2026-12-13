#ifndef TB_UI_VIEWS_BOOKS_VIEW_HPP
#define TB_UI_VIEWS_BOOKS_VIEW_HPP

#include "ui/views/GenericView.hpp"
#include "ui/BookViewData.hpp"
#include "ui/stores/BookStore.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tb::ui
{

class BooksView : public tb::ui::GenericView
{
public:
	BooksView(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> data
	);

	~BooksView() override;

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	void RenderListMode();
	void RenderViewMode();
	void RenderEditMode();
	void RenderCreateMode();
	void RenderBookForm(bool is_edit_mode);

	void FetchPage(std::uint32_t page, bool force_refresh = false);
	void LoadBookForDetail(const std::string& guid);
	void PopulateFormFromBook(const tb::dto::Book& book);

	void OnBookCreate(const tb::ui::BookStore::BookResult& result);
	void OnBookEdit(const tb::ui::BookStore::BookResult& result);

	tb::ui::BookStore& GetBookStore();
	std::string Tr(std::string_view key, std::string_view fallback) const;

	// Lifetime flag checked on the UI thread to ignore late BookStore callbacks after view destruction.
	std::shared_ptr<bool> m_alive{ std::make_shared<bool>(true) };

	// List mode state
	std::vector<tb::dto::Book> m_books;
	std::array<char, 256> m_searchBuffer{};
	std::string m_activeSearchTerm;
	std::uint32_t m_currentPage{ 0 };
	std::uint32_t m_pageSize{ 20 };
	std::uint64_t m_lastKnownTotalCount{ 0 };
	bool m_hadTotalCount{ false };
	bool m_hasFetchedInitialPage{ false };
	bool m_isLoadingList{ false };

	// Delete confirmation modal state
	std::string m_pendingDeleteGuid;
	std::string m_pendingDeleteName;
	bool m_openDeletePopup{ false };
	bool m_closeDeletePopup{ false };
	bool m_isDeleting{ false };

	// View / Edit / Create state
	std::optional<tb::dto::Book> m_book;
	std::array<char, 256> m_nameBuffer{};
	std::array<char, 2048> m_descriptionBuffer{};
	bool m_openedFromView{ false };
	bool m_isLoadingBook{ false };
	bool m_bookLoadRequested{ false };
	bool m_isSubmitting{ false };
	std::string m_errorMessage;

}; // cl BooksView

} // ns tb::ui

#endif