#ifndef TB_UI_STORES_PARTNER_STORE_HPP
#define TB_UI_STORES_PARTNER_STORE_HPP

#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/Partner.hpp"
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

class PartnerStore : public tb::ui::GenericStore
{
public:
	using PartnerResult = tb::dto::DataResult<tb::dto::Partner>;
	using PartnerListResult = tb::dto::SlicedDataResult<tb::dto::Partner>;
	using PartnerCountResult = tb::dto::DataCountResult;
	using DeletePartnerResult = tb::dto::EmptyDataResult;

	template<typename Result>
	using PartnerCallback = std::function<void(const Result&)>;

	PartnerStore(tb::db::DatabaseWorker& db_worker, const BookStore& book_store);

	// CRUD Operations (scoped to the active book)
	void CreatePartner(tb::dto::CreatePartnerCommand command, PartnerCallback<PartnerResult> callback);
	void UpdatePartner(const tb::dto::UpdatePartnerCommand& command, PartnerCallback<PartnerResult> callback);
	void DeletePartner(const std::string& guid, PartnerCallback<DeletePartnerResult> callback);
	void GetPartner(const std::string& guid, PartnerCallback<PartnerResult> callback);

	// Lazy-loaded Pagination & Cache Control
	void GetPage(
		std::uint32_t page_index,
		std::uint32_t page_size,
		PartnerCallback<PartnerListResult> callback,
		tb::dto::QueryPartnerCommand filter = {},
		bool force_refresh = false
	);

	void Refresh(PartnerCallback<DeletePartnerResult> callback = nullptr);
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
		const tb::dto::QueryPartnerCommand& lhs,
		const tb::dto::QueryPartnerCommand& rhs
	) noexcept;

	[[nodiscard]] std::optional<std::vector<tb::dto::Partner>> TryBuildPageFromCache(
		std::uint32_t offset,
		std::uint32_t page_size
	) const;

	tb::db::DatabaseWorker& m_dbWorker;
	const BookStore& m_bookStore;

	std::string m_cachedBookGuid;
	std::unordered_map<std::uint32_t, tb::dto::Partner> m_cachedPartners;
	std::optional<std::uint64_t> m_totalCount;
	tb::dto::QueryPartnerCommand m_activeFilter{};
	std::uint64_t m_generation{ 0 };
}; // cl PartnerStore

} // ns tb::ui

#endif