#include "core/db/repo/PartnerRepository.hpp"
#include "ui/stores/PartnerStore.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <utility>

namespace tb::ui
{

PartnerStore::PartnerStore(tb::db::DatabaseWorker& db_worker, const BookStore& book_store)
	: m_dbWorker(db_worker)
	, m_bookStore(book_store)
{
}

void PartnerStore::CreatePartner(tb::dto::CreatePartnerCommand command, PartnerCallback<PartnerResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		PartnerResult errorResult;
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
			auto partnerRepo = tb::db::PartnerRepository(session.Session());
			auto result = partnerRepo.Create(command);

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

void PartnerStore::UpdatePartner(const tb::dto::UpdatePartnerCommand& command, PartnerCallback<PartnerResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		PartnerResult errorResult;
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
			auto partnerRepo = tb::db::PartnerRepository(session.Session());

			auto existing = partnerRepo.GetOne(command.guid);
			if (existing.error)
			{
				this->PostTask([result = std::move(existing), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			if (existing.data.book_guid != activeBookGuid)
			{
				PartnerResult scopeError;
				scopeError.error = true;
				scopeError.error_message = "The requested partner does not belong to the active book.";
				this->PostTask([result = std::move(scopeError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			auto result = partnerRepo.Update(command);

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

void PartnerStore::DeletePartner(const std::string& guid, PartnerCallback<DeletePartnerResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		DeletePartnerResult errorResult;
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
			auto partnerRepo = tb::db::PartnerRepository(session.Session());

			auto existing = partnerRepo.GetOne(guid);
			if (existing.error)
			{
				DeletePartnerResult lookupError;
				lookupError.error = true;
				lookupError.error_message = std::move(existing.error_message);
				this->PostTask([result = std::move(lookupError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			if (existing.data.book_guid != activeBookGuid)
			{
				DeletePartnerResult scopeError;
				scopeError.error = true;
				scopeError.error_message = "The requested partner does not belong to the active book.";
				this->PostTask([result = std::move(scopeError), ui_callback = std::move(ui_callback)]() mutable {
					if (ui_callback) ui_callback(result);
					});
				return;
			}

			auto result = partnerRepo.Delete(guid);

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

void PartnerStore::GetPartner(const std::string& guid, PartnerCallback<PartnerResult> callback)
{
	SyncActiveBook();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		PartnerResult errorResult;
		errorResult.error = true;
		errorResult.error_message = "No active book selected.";
		PostTask([result = std::move(errorResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	for (const auto& [offset, partner] : m_cachedPartners)
	{
		if (partner.guid == guid)
		{
			PartnerResult cachedResult;
			cachedResult.data = partner;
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
			auto partnerRepo = tb::db::PartnerRepository(session.Session());
			auto result = partnerRepo.GetOne(guid);

			if (!result.error && result.data.book_guid != activeBookGuid)
			{
				result.data = {};
				result.error = true;
				result.error_message = "The requested partner does not belong to the active book.";
			}

			this->PostTask(
				[this, generation, result = std::move(result), ui_callback = std::move(ui_callback)]() mutable {
					if (generation == m_generation && !result.error)
					{
						for (auto& [offset, cached] : m_cachedPartners)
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

void PartnerStore::GetPage(
	std::uint32_t page_index,
	std::uint32_t page_size,
	PartnerCallback<PartnerListResult> callback,
	tb::dto::QueryPartnerCommand filter,
	bool force_refresh)
{
	SyncActiveBook();

	if (page_size == 0)
	{
		PartnerListResult emptyResult;
		PostTask([result = std::move(emptyResult), ui_callback = std::move(callback)]() mutable {
			if (ui_callback) ui_callback(result);
			});
		return;
	}

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		PartnerListResult errorResult;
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
		PartnerListResult result;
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
			auto partnerRepo = tb::db::PartnerRepository(session.Session());

			std::optional<PartnerCountResult> countResult;
			if (needCount)
			{
				countResult = partnerRepo.Count(filter);
			}

			auto sliceResult = partnerRepo.GetMany(filter);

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
								m_cachedPartners[offset + i] = sliceResult.data[i];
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

void PartnerStore::Refresh(PartnerCallback<DeletePartnerResult> callback)
{
	SyncActiveBook();
	InvalidateCache();

	const auto& activeBook = m_bookStore.GetActiveBook();
	if (!activeBook.has_value())
	{
		DeletePartnerResult errorResult;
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
			auto partnerRepo = tb::db::PartnerRepository(session.Session());
			auto countResult = partnerRepo.Count(filter);

			DeletePartnerResult result;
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

void PartnerStore::InvalidateCache()
{
	m_cachedPartners.clear();
	m_totalCount.reset();
	++m_generation;
}

std::uint64_t PartnerStore::GetTotalCount() const noexcept
{
	return HasValidCountForActiveBook() ? *m_totalCount : 0;
}

std::uint32_t PartnerStore::GetTotalPages(std::uint32_t page_size) const noexcept
{
	if (page_size == 0 || !HasValidCountForActiveBook() || *m_totalCount == 0)
	{
		return 0;
	}

	return static_cast<std::uint32_t>((*m_totalCount + page_size - 1) / page_size);
}

bool PartnerStore::HasTotalCount() const noexcept
{
	return HasValidCountForActiveBook();
}

void PartnerStore::SyncActiveBook()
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

bool PartnerStore::HasValidCountForActiveBook() const noexcept
{
	const auto& activeBook = m_bookStore.GetActiveBook();
	return m_totalCount.has_value() && activeBook.has_value() && activeBook->guid == m_cachedBookGuid;
}

bool PartnerStore::AreFiltersEqual(
	const tb::dto::QueryPartnerCommand& lhs,
	const tb::dto::QueryPartnerCommand& rhs) noexcept
{
	return lhs.search_term == rhs.search_term &&
		lhs.book_guid == rhs.book_guid;
}

std::optional<std::vector<tb::dto::Partner>> PartnerStore::TryBuildPageFromCache(
	std::uint32_t offset,
	std::uint32_t page_size) const
{
	if (!m_totalCount.has_value())
	{
		return std::nullopt;
	}

	if (offset >= *m_totalCount)
	{
		return std::vector<tb::dto::Partner>{};
	}

	const auto remaining = *m_totalCount - offset;
	const auto expectedCount = static_cast<std::uint32_t>(std::min<std::uint64_t>(page_size, remaining));

	std::vector<tb::dto::Partner> page;
	page.reserve(expectedCount);

	for (std::uint32_t i = 0; i < expectedCount; ++i)
	{
		const auto it = m_cachedPartners.find(offset + i);
		if (it == m_cachedPartners.end())
		{
			return std::nullopt;
		}
		page.push_back(it->second);
	}

	return page;
}

void PartnerStore::ResetStore()
{
	ClearTasks();
	InvalidateCache();
	m_activeFilter = {};
	m_cachedBookGuid.clear();
	TB_LOG_CORE_INF("PartnerStore::ResetStore - Store reset");
}

} // ns tb::ui