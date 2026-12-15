#include "core/db/repo/PartnerRepository.hpp"
#include "core/models/dbo/User.hpp"
#include "utils/Logger.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include <Wt/Dbo/Dbo.h>

namespace
{

tb::dto::Partner MapToDto(const Wt::Dbo::ptr<tb::dbo::Partner>& partnerPtr)
{
	tb::dto::Partner dto{};
	dto.guid = partnerPtr->GetId();
	dto.name1 = partnerPtr->GetName1();
	dto.name2 = partnerPtr->GetName2();
	dto.name3 = partnerPtr->GetName3();

	if (const auto& book = partnerPtr->GetBook())
	{
		dto.book_guid = book.id();
		dto.book_name = book->GetName();
	}

	dto.created_on = partnerPtr->GetCreatedOn().toTimePoint();
	dto.updated_on = partnerPtr->GetUpdatedOn().toTimePoint();
	return dto;
}

template<typename QueryType>
void ApplyPartnerFilters(QueryType& dbQuery, const tb::dto::QueryPartnerCommand& filter)
{
	if (!filter.search_term.empty())
	{
		const std::string pattern = "%" + filter.search_term + "%";
		dbQuery.where("(name1 LIKE ? OR name2 LIKE ? OR name3 LIKE ?)")
			.bind(pattern)
			.bind(pattern)
			.bind(pattern);
	}
	if (!filter.book_guid.empty())
	{
		dbQuery.where("book_guid = ?").bind(filter.book_guid);
	}
}

} // ns

namespace tb::db
{

PartnerRepository::PartnerRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{
}

tb::dto::DataResult<tb::dto::Partner> PartnerRepository::Create(const tb::dto::CreatePartnerCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Partner> result{};

	TB_LOG_CORE_TRC("PartnerRepository::Create - Creating partner '{}'.", data.name1);

	try
	{
		if (data.name1.empty())
		{
			error = true;
			errorMsg = "Partner primary name (Name 1) cannot be empty.";
		}
		else if (data.book_guid.empty())
		{
			error = true;
			errorMsg = "Book is required.";
		}

		if (error)
		{
			TB_LOG_CORE_WRN("PartnerRepository::Create - Validation failed: {}", errorMsg);
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto bookPtr = dbSession->find<tb::dbo::Book>().where("guid = ?").bind(data.book_guid).resultValue();
			if (!bookPtr)
			{
				error = true;
				errorMsg = "The selected book does not exist.";
				TB_LOG_CORE_WRN("PartnerRepository::Create - Book not found (GUID: {}).", data.book_guid);
			}
			else
			{
				auto partner = std::make_unique<tb::dbo::Partner>();
				partner->SetName1(data.name1);
				partner->SetName2(data.name2);
				partner->SetName3(data.name3);
				partner->SetBook(bookPtr);

				auto partnerPtr = dbSession->add(std::move(partner));
				trx.commit();

				// Re-open read transaction so MapToDto resolves the related Book pointer cleanly.
				Wt::Dbo::Transaction readTrx{ *dbSession };
				result.data = MapToDto(partnerPtr);
				readTrx.commit();

				TB_LOG_CORE_INF("PartnerRepository::Create - Created partner '{}' (GUID: {}).", result.data.name1, result.data.guid);
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while creating partner. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::Create - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while creating partner. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::Create - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Partner> PartnerRepository::Update(const tb::dto::UpdatePartnerCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Partner> result{};

	TB_LOG_CORE_TRC("PartnerRepository::Update - Updating partner (GUID: {}).", data.guid);

	try
	{
		if (data.name1.empty())
		{
			error = true;
			errorMsg = "Partner primary name (Name 1) cannot be empty.";
			TB_LOG_CORE_WRN("PartnerRepository::Update - Validation failed (GUID: {}): {}", data.guid, errorMsg);
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto partnerPtr = dbSession->find<tb::dbo::Partner>().where("guid = ?").bind(data.guid).resultValue();
			if (!partnerPtr)
			{
				error = true;
				errorMsg = "The requested partner does not exist.";
				TB_LOG_CORE_WRN("PartnerRepository::Update - Partner not found (GUID: {}).", data.guid);
			}
			else
			{
				auto partner = partnerPtr.modify();
				partner->SetName1(data.name1);
				partner->SetName2(data.name2);
				partner->SetName3(data.name3);

				trx.commit();

				Wt::Dbo::Transaction readTrx{ *dbSession };
				result.data = MapToDto(partnerPtr);
				readTrx.commit();

				TB_LOG_CORE_INF("PartnerRepository::Update - Updated partner (GUID: {}).", result.data.guid);
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while updating partner. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::Update - Database error (GUID: {}): {}", data.guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while updating partner. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::Update - Unexpected error (GUID: {}): {}", data.guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::EmptyDataResult PartnerRepository::Delete(const std::string& guid)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::EmptyDataResult result{};

	TB_LOG_CORE_TRC("PartnerRepository::Delete - Deleting partner (GUID: {}).", guid);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto partnerPtr = dbSession->find<tb::dbo::Partner>().where("guid = ?").bind(guid).resultValue();
		if (!partnerPtr)
		{
			error = true;
			errorMsg = "The requested partner does not exist.";
			TB_LOG_CORE_WRN("PartnerRepository::Delete - Partner not found (GUID: {}).", guid);
		}
		else
		{
			partnerPtr.remove();
			trx.commit();
			TB_LOG_CORE_INF("PartnerRepository::Delete - Deleted partner (GUID: {}).", guid);
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while deleting partner. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::Delete - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while deleting partner. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::Delete - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Partner> PartnerRepository::GetOne(const std::string& guid) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Partner> result{};

	TB_LOG_CORE_TRC("PartnerRepository::GetOne - Fetching partner (GUID: {}).", guid);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto partnerPtr = dbSession->find<tb::dbo::Partner>().where("guid = ?").bind(guid).resultValue();
		if (!partnerPtr)
		{
			error = true;
			errorMsg = "The requested partner does not exist.";
			TB_LOG_CORE_WRN("PartnerRepository::GetOne - Partner not found (GUID: {}).", guid);
		}
		else
		{
			result.data = MapToDto(partnerPtr);
			TB_LOG_CORE_DBG("PartnerRepository::GetOne - Fetched partner '{}' (GUID: {}).", result.data.name1, result.data.guid);
		}

		trx.commit();
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching partner. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::GetOne - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching partner. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::GetOne - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::SlicedDataResult<tb::dto::Partner> PartnerRepository::GetMany(const tb::dto::QueryPartnerCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::SlicedDataResult<tb::dto::Partner> result{};
	result.offset = query.offset;

	TB_LOG_CORE_TRC(
		"PartnerRepository::GetMany - Fetching partners (offset: {}, limit: {}, search: '{}').",
		query.offset,
		query.limit,
		query.search_term
	);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto findQuery = dbSession->find<tb::dbo::Partner>();
		ApplyPartnerFilters(findQuery, query);

		auto partners = findQuery
			.orderBy("created_on DESC")
			.limit(static_cast<int>(query.limit))
			.offset(static_cast<int>(query.offset))
			.resultList();

		result.data.reserve(partners.size());
		for (const auto& partnerPtr : partners)
		{
			result.data.push_back(MapToDto(partnerPtr));
		}

		trx.commit();
		TB_LOG_CORE_DBG("PartnerRepository::GetMany - Fetched {} partner(s).", result.data.size());
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching partners. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::GetMany - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching partners. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::GetMany - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data.clear();
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataCountResult PartnerRepository::Count(const tb::dto::QueryPartnerCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataCountResult result{};

	TB_LOG_CORE_TRC("PartnerRepository::Count - Counting partners.");

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto countQuery = dbSession->query<int>("SELECT COUNT(*) FROM partner");
		ApplyPartnerFilters(countQuery, query);

		const int total = countQuery.resultValue();
		result.count = static_cast<std::uint64_t>(total);

		trx.commit();
		TB_LOG_CORE_DBG("PartnerRepository::Count - Total partners: {}.", result.count);
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while counting partners. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::Count - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while counting partners. Details: {}", e.what());
		TB_LOG_CORE_ERR("PartnerRepository::Count - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.count = 0;
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

} // ns tb::db