#include "core/db/repo/ProductRepository.hpp"
#include "ui/stores/ProductStore.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <utility>

namespace tb::ui
{

ProductStore::ProductStore(tb::db::DatabaseWorker& db_worker, const BookStore& book_store)
	: m_dbWorker(db_worker)
	, m_bookStore(book_store)
{
}

void ProductStore::CreateProduct(tb::dto::CreateProductCommand command, ProductCallback<ProductResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		ProductResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	command.book_guid = activeBook->guid;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, command = std::move(command), ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto productRepo = tb::db::ProductRepository(session.Session());
			auto result = productRepo.Create(command);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					// Invalidate cached slices because creating a product may update parent is_leaf flags and total count.
					if (generation == m_generation && !result.error)
					{
						InvalidateCache();
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void ProductStore::UpdateProduct(const tb::dto::UpdateProductCommand& command, ProductCallback<ProductResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		ProductResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, command = command, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto productRepo = tb::db::ProductRepository(session.Session());

			auto existing = productRepo.GetOne(command.guid);
			if (existing.error)
			{
				this->PostTask([result = std::move(existing), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			if (existing.data.book_guid != activeBookGuid)
			{
				ProductResult scopeError;
				scopeError.error = true;
				scopeError.error_message = "The requested product does not belong to the active book.";
				this->PostTask([result = std::move(scopeError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			auto result = productRepo.Update(command);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					// Invalidate cached slices because reparenting can alter parent is_leaf flags and descendant depths.
					if (generation == m_generation && !result.error)
					{
						InvalidateCache();
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void ProductStore::DeleteProduct(const std::string& guid, ProductCallback<DeleteProductResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		DeleteProductResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, guid = guid, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto productRepo = tb::db::ProductRepository(session.Session());

			auto existing = productRepo.GetOne(guid);
			if (existing.error)
			{
				DeleteProductResult lookupError;
				lookupError.error = true;
				lookupError.error_message = std::move(existing.error_message);
				this->PostTask([result = std::move(lookupError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			if (existing.data.book_guid != activeBookGuid)
			{
				DeleteProductResult scopeError;
				scopeError.error = true;
				scopeError.error_message = "The requested product does not belong to the active book.";
				this->PostTask([result = std::move(scopeError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			auto result = productRepo.Delete(guid);

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						InvalidateCache();
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void ProductStore::GetProduct(const std::string& guid, ProductCallback<ProductResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		ProductResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	for (const auto& [offset, product] : m_cachedProducts)
	{
		if (product.guid == guid)
		{
			ProductResult cachedResult;
			cachedResult.data = product;
			PostTask([result = std::move(cachedResult), ui_callback = std::move(callback)]() mutable {
				if (ui_callback) ui_callback(result);
				});
			return;
		}
	}

	const std::string activeBookGuid = activeBook->guid;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, activeBookGuid, guid = guid, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto productRepo = tb::db::ProductRepository(session.Session());
			auto result = productRepo.GetOne(guid);

			if (!result.error && result.data.book_guid != activeBookGuid)
			{
				result.data = {};
				result.error = true;
				result.error_message = "The requested product does not belong to the active book.";
			}

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						for (auto& [offset, cached] : m_cachedProducts)
						{
							if (cached.guid == result.data.guid)
							{
								cached = result.data;
								break;
							}
						}
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void ProductStore::GetPage(
	std::uint32_t page_index,
	std::uint32_t page_size,
	ProductCallback<ProductListResult> callback,
	tb::dto::QueryProductCommand filter,
	bool force_refresh)
{
	SyncActiveBook();

	if (page_size == 0)
	{
		ProductListResult emptyResult;
		PostTask([result = std::move(emptyResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		ProductListResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	filter.book_guid = activeBook->guid;
	filter.offset = page_index * page_size;
	filter.limit = page_size;

	if (force_refresh || !AreFiltersEqual(filter, m_activeFilter))
	{
		InvalidateCache();
		m_activeFilter = filter;
	}

	if (auto cachedSlice = TryBuildPageFromCache(filter.offset, page_size))
	{
		ProductListResult result;
		result.offset = filter.offset;
		result.data = std::move(*cachedSlice);

		PostTask([result = std::move(result), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto generation = m_generation;
	const bool needCount = !m_totalCount.has_value();

	m_dbWorker.PostUserTask(
		[this, generation, filter, needCount, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto productRepo = tb::db::ProductRepository(session.Session());

			std::optional<ProductCountResult> countResult;
			if (needCount)
			{
				countResult = productRepo.Count(filter);
			}

			auto sliceResult = productRepo.GetMany(filter);

			this->PostTask(
				[this, generation, offset = filter.offset, countResult = std::move(countResult), sliceResult = std::move(sliceResult), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation)
					{
						if (countResult && !countResult->error)
						{
							m_totalCount = countResult->count;
						}

						if (!sliceResult.error)
						{
							for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(sliceResult.data.size()); ++i)
							{
								m_cachedProducts[offset + i] = sliceResult.data[i];
							}
						}
					}

					if (ui_callback)
					{
						ui_callback(sliceResult);
					}
				}
			);
		}
	);
}

void ProductStore::Refresh(ProductCallback<DeleteProductResult> callback)
{
	SyncActiveBook();
	InvalidateCache();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		DeleteProductResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	m_activeFilter.book_guid = activeBook->guid;
	const auto filter = m_activeFilter;
	const auto generation = m_generation;

	m_dbWorker.PostUserTask(
		[this, generation, filter, ui_callback = std::move(callback)](const tb::db::UserSession& session) mutable {
			auto productRepo = tb::db::ProductRepository(session.Session());
			auto countResult = productRepo.Count(filter);

			DeleteProductResult result;
			result.error = countResult.error;
			result.error_message = std::move(countResult.error_message);

			this->PostTask(
				[this, generation, count = countResult.count, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						m_totalCount = count;
					}
					if (ui_callback)
					{
						ui_callback(result);
					}
				}
			);
		}
	);
}

void ProductStore::InvalidateCache()
{
	m_cachedProducts.clear();
	m_totalCount.reset();
	++m_generation;
}

std::uint64_t ProductStore::GetTotalCount() const noexcept
{
	return HasValidCountForActiveBook() ? *m_totalCount : 0;
}

std::uint32_t ProductStore::GetTotalPages(std::uint32_t page_size) const noexcept
{
	if (page_size == 0 || !HasValidCountForActiveBook() || *m_totalCount == 0)
	{
		return 0;
	}

	return static_cast<std::uint32_t>((*m_totalCount + page_size - 1) / page_size);
}

bool ProductStore::HasTotalCount() const noexcept
{
	return HasValidCountForActiveBook();
}

void ProductStore::SyncActiveBook()
{
	const auto& activeBook = m_bookStore.GetActiveBook();
	const std::string currentGuid = activeBook.has_value() ? activeBook->guid : std::string{};

	if (currentGuid != m_cachedBookGuid)
	{
		InvalidateCache();
		m_activeFilter = {};
		m_cachedBookGuid = currentGuid;
	}
}

bool ProductStore::HasValidCountForActiveBook() const noexcept
{
	const auto& activeBook = m_bookStore.GetActiveBook();
	return m_totalCount.has_value() && activeBook.has_value() && activeBook->guid == m_cachedBookGuid;
}

bool ProductStore::AreFiltersEqual(
	const tb::dto::QueryProductCommand& lhs,
	const tb::dto::QueryProductCommand& rhs) noexcept
{
	return lhs.search_term == rhs.search_term &&
		lhs.book_guid == rhs.book_guid &&
		lhs.currency_guid == rhs.currency_guid &&
		lhs.partner_guid == rhs.partner_guid &&
		lhs.parent_guid == rhs.parent_guid &&
		lhs.root_only == rhs.root_only &&
		lhs.replaced_by_guid == rhs.replaced_by_guid &&
		lhs.depth_level == rhs.depth_level &&
		lhs.is_leaf == rhs.is_leaf &&
		lhs.min_price == rhs.min_price &&
		lhs.max_price == rhs.max_price &&
		lhs.valid_at == rhs.valid_at;
}

std::optional<std::vector<tb::dto::Product>> ProductStore::TryBuildPageFromCache(
	std::uint32_t offset,
	std::uint32_t page_size) const
{
	if (!m_totalCount.has_value())
	{
		return std::nullopt;
	}

	if (offset >= *m_totalCount)
	{
		return std::vector<tb::dto::Product>{};
	}

	const auto remaining = *m_totalCount - offset;
	const auto expectedCount = static_cast<std::uint32_t>(std::min<std::uint64_t>(page_size, remaining));

	std::vector<tb::dto::Product> page;
	page.reserve(expectedCount);

	for (std::uint32_t i = 0; i < expectedCount; ++i)
	{
		const auto it = m_cachedProducts.find(offset + i);
		if (it == m_cachedProducts.end())
		{
			return std::nullopt;
		}
		page.push_back(it->second);
	}

	return page;
}

void ProductStore::ResetStore()
{
	ClearTasks();
	InvalidateCache();
	m_activeFilter = {};
	m_cachedBookGuid.clear();
	TB_LOG_CORE_INF("ProductStore::ResetStore - Store reset");
}

} // ns tb::ui