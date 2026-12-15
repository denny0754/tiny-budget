#ifndef TB_UI_STORES_PRODUCT_STORE_HPP
#define TB_UI_STORES_PRODUCT_STORE_HPP

#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/Product.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/stores/GenericStore.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tb::ui
{

class ProductStore : public tb::ui::GenericStore
{
public:
	using ProductResult = tb::dto::DataResult<tb::dto::Product>;
	using ProductListResult = tb::dto::SlicedDataResult<tb::dto::Product>;
	using ProductCountResult = tb::dto::DataCountResult;
	using DeleteProductResult = tb::dto::EmptyDataResult;

	template<typename Result>
	using ProductCallback = std::function<void(const Result&)>;

	ProductStore(tb::db::DatabaseWorker& db_worker, const BookStore& book_store);

	// CRUD Operations (scoped to the active book)
	void CreateProduct(tb::dto::CreateProductCommand command, ProductCallback<ProductResult> callback);
	void UpdateProduct(const tb::dto::UpdateProductCommand& command, ProductCallback<ProductResult> callback);
	void DeleteProduct(const std::string& guid, ProductCallback<DeleteProductResult> callback);
	void GetProduct(const std::string& guid, ProductCallback<ProductResult> callback);

	// Lazy-loaded Pagination & Cache Control
	void GetPage(
		std::uint32_t page_index,
		std::uint32_t page_size,
		ProductCallback<ProductListResult> callback,
		tb::dto::QueryProductCommand filter = {},
		bool force_refresh = false
	);

	void Refresh(ProductCallback<DeleteProductResult> callback = nullptr);
	void InvalidateCache();

	[[nodiscard]] std::uint64_t GetTotalCount() const noexcept;
	[[nodiscard]] std::uint32_t GetTotalPages(std::uint32_t page_size) const noexcept;
	[[nodiscard]] bool HasTotalCount() const noexcept;

protected:
	void ResetStore() override;

private:
	void SyncActiveBook();
	[[nodiscard]] bool HasValidCountForActiveBook() const noexcept;

	[[nodiscard]] static bool AreFiltersEqual(
		const tb::dto::QueryProductCommand& lhs,
		const tb::dto::QueryProductCommand& rhs
	) noexcept;

	[[nodiscard]] std::optional<std::vector<tb::dto::Product>> TryBuildPageFromCache(
		std::uint32_t offset,
		std::uint32_t page_size
	) const;

	tb::db::DatabaseWorker& m_dbWorker;
	const BookStore& m_bookStore;

	std::string m_cachedBookGuid;
	std::unordered_map<std::uint32_t, tb::dto::Product> m_cachedProducts;
	std::optional<std::uint64_t> m_totalCount;
	tb::dto::QueryProductCommand m_activeFilter{};
	std::uint64_t m_generation{ 0 };
}; // cl ProductStore

} // ns tb::ui

#endif