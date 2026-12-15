#include "core/db/repo/CurrencyRepository.hpp"
#include "core/models/dbo/User.hpp"
#include "utils/Logger.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include <Wt/Dbo/Dbo.h>

namespace
{

tb::dto::Currency MapToDto(
	const Wt::Dbo::ptr<tb::dbo::Currency>& currencyPtr,
	const std::string& languageIsoCode)
{
	tb::dto::Currency dto{};
	dto.guid = currencyPtr->GetId();
	dto.code = currencyPtr->GetCode();
	dto.symbol = currencyPtr->GetSymbol();
	dto.decimal_places = currencyPtr->GetDecimalPlaces();

	if (!languageIsoCode.empty())
	{
		if (const auto localized = currencyPtr->GetLocalizedText(languageIsoCode))
		{
			dto.label = localized->GetLabel();
		}
	}

	if (dto.label.empty())
	{
		if (const auto fallback = currencyPtr->GetLocalizedText("en"))
		{
			dto.label = fallback->GetLabel();
		}
	}

	dto.created_on = currencyPtr->GetCreatedOn().toTimePoint();
	dto.updated_on = currencyPtr->GetUpdatedOn().toTimePoint();
	return dto;
}

template<typename QueryType>
void ApplyCurrencyFilters(QueryType& dbQuery, const tb::dto::QueryCurrencyCommand& filter)
{
	if (!filter.search_term.empty())
	{
		const std::string pattern = "%" + filter.search_term + "%";
		dbQuery.where("(code LIKE ? OR symbol LIKE ?)")
			.bind(pattern)
			.bind(pattern);
	}
}

} // ns

namespace tb::db
{

CurrencyRepository::CurrencyRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{
}

tb::dto::DataResult<tb::dto::Currency> CurrencyRepository::GetOne(
	const std::string& guid,
	const std::string& language_iso_code) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Currency> result{};

	TB_LOG_CORE_TRC("CurrencyRepository::GetOne - Fetching currency (GUID: {}).", guid);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto currencyPtr = dbSession->find<tb::dbo::Currency>()
			.where("guid = ?")
			.bind(guid)
			.resultValue();

		if (!currencyPtr)
		{
			error = true;
			errorMsg = "The requested currency does not exist.";
			TB_LOG_CORE_WRN("CurrencyRepository::GetOne - Currency not found (GUID: {}).", guid);
		}
		else
		{
			result.data = MapToDto(currencyPtr, language_iso_code);
			TB_LOG_CORE_DBG("CurrencyRepository::GetOne - Fetched currency '{}' (GUID: {}).", result.data.code, result.data.guid);
		}

		trx.commit();
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching currency. Details: {}", e.what());
		TB_LOG_CORE_ERR("CurrencyRepository::GetOne - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching currency. Details: {}", e.what());
		TB_LOG_CORE_ERR("CurrencyRepository::GetOne - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::SlicedDataResult<tb::dto::Currency> CurrencyRepository::GetMany(const tb::dto::QueryCurrencyCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::SlicedDataResult<tb::dto::Currency> result{};
	result.offset = query.offset;

	TB_LOG_CORE_TRC(
		"CurrencyRepository::GetMany - Fetching currencies (offset: {}, limit: {}, search: '{}', lang: '{}').",
		query.offset,
		query.limit,
		query.search_term,
		query.language_iso_code
	);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto findQuery = dbSession->find<tb::dbo::Currency>();
		ApplyCurrencyFilters(findQuery, query);

		auto currencies = findQuery
			.orderBy("code ASC")
			.limit(static_cast<int>(query.limit))
			.offset(static_cast<int>(query.offset))
			.resultList();

		result.data.reserve(currencies.size());
		for (const auto& currencyPtr : currencies)
		{
			result.data.push_back(MapToDto(currencyPtr, query.language_iso_code));
		}

		trx.commit();
		TB_LOG_CORE_DBG("CurrencyRepository::GetMany - Fetched {} currency(ies).", result.data.size());
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching currencies. Details: {}", e.what());
		TB_LOG_CORE_ERR("CurrencyRepository::GetMany - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching currencies. Details: {}", e.what());
		TB_LOG_CORE_ERR("CurrencyRepository::GetMany - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data.clear();
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataCountResult CurrencyRepository::Count(const tb::dto::QueryCurrencyCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataCountResult result{};

	TB_LOG_CORE_TRC("CurrencyRepository::Count - Counting currencies.");

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto countQuery = dbSession->query<int>("SELECT COUNT(*) FROM currency");
		ApplyCurrencyFilters(countQuery, query);

		const int total = countQuery.resultValue();
		result.count = static_cast<std::uint64_t>(total);

		trx.commit();
		TB_LOG_CORE_DBG("CurrencyRepository::Count - Total currencies: {}.", result.count);
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while counting currencies. Details: {}", e.what());
		TB_LOG_CORE_ERR("CurrencyRepository::Count - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while counting currencies. Details: {}", e.what());
		TB_LOG_CORE_ERR("CurrencyRepository::Count - Unexpected error: {}", e.what());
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