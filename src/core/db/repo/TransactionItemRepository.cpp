#include "core/db/repo/TransactionItemRepository.hpp"
#include "core/models/dbo/User.hpp"
#include "utils/Logger.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include <Wt/Dbo/Dbo.h>

namespace
{

template<typename NamedEntity>
std::string FormatThreePartName(const NamedEntity& entity)
{
	std::string fullName = entity.GetName1();
	if (!entity.GetName2().empty())
	{
		if (!fullName.empty()) fullName += ' ';
		fullName += entity.GetName2();
	}
	if (!entity.GetName3().empty())
	{
		if (!fullName.empty()) fullName += ' ';
		fullName += entity.GetName3();
	}
	return fullName;
}

tb::dto::TransactionItem MapToDto(const Wt::Dbo::ptr<tb::dbo::TransactionItem>& itemPtr)
{
	tb::dto::TransactionItem dto{};
	dto.guid = itemPtr->GetId();
	dto.line_number = itemPtr->GetLineNumber();
	dto.amount = itemPtr->GetAmount();
	dto.quantity = itemPtr->GetQuantity();
	dto.memo = itemPtr->GetMemo();

	if (const auto& trx = itemPtr->GetTransaction())
	{
		dto.transaction_guid = trx.id();
	}
	if (const auto& book = itemPtr->GetBook())
	{
		dto.book_guid = book.id();
		dto.book_name = book->GetName();
	}
	if (const auto& account = itemPtr->GetAccount())
	{
		dto.account_guid = account.id();
		dto.account_name = FormatThreePartName(*account);
	}
	if (const auto& partner = itemPtr->GetPartner())
	{
		dto.partner_guid = partner.id();
		dto.partner_name = FormatThreePartName(*partner);
	}
	if (const auto& product = itemPtr->GetProduct())
	{
		dto.product_guid = product.id();
		dto.product_name = product->GetName();
	}

	if (itemPtr->GetCreatedOn().isValid())
	{
		dto.created_on = itemPtr->GetCreatedOn().toTimePoint();
	}
	if (itemPtr->GetUpdatedOn().isValid())
	{
		dto.updated_on = itemPtr->GetUpdatedOn().toTimePoint();
	}

	return dto;
}

template<typename QueryType>
void ApplyTransactionItemFilters(QueryType& dbQuery, const tb::dto::QueryTransactionItemCommand& filter)
{
	if (!filter.search_term.empty())
	{
		const std::string pattern = "%" + filter.search_term + "%";
		dbQuery.where("memo LIKE ?").bind(pattern);
	}
	if (!filter.book_guid.empty())
	{
		dbQuery.where("book_guid = ?").bind(filter.book_guid);
	}
	if (!filter.transaction_guid.empty())
	{
		dbQuery.where("transaction_guid = ?").bind(filter.transaction_guid);
	}
	if (!filter.account_guid.empty())
	{
		dbQuery.where("account_guid = ?").bind(filter.account_guid);
	}
	if (!filter.partner_guid.empty())
	{
		dbQuery.where("partner_guid = ?").bind(filter.partner_guid);
	}
	if (!filter.product_guid.empty())
	{
		dbQuery.where("product_guid = ?").bind(filter.product_guid);
	}
	if (filter.has_product.has_value())
	{
		dbQuery.where(*filter.has_product ? "product_guid IS NOT NULL" : "product_guid IS NULL");
	}
	if (filter.line_number.has_value())
	{
		dbQuery.where("line_number = ?").bind(*filter.line_number);
	}
	if (filter.min_amount.has_value())
	{
		dbQuery.where("amount >= ?").bind(*filter.min_amount);
	}
	if (filter.max_amount.has_value())
	{
		dbQuery.where("amount <= ?").bind(*filter.max_amount);
	}
	if (filter.min_quantity.has_value())
	{
		dbQuery.where("quantity >= ?").bind(*filter.min_quantity);
	}
	if (filter.max_quantity.has_value())
	{
		dbQuery.where("quantity <= ?").bind(*filter.max_quantity);
	}
	if (filter.created_from.has_value())
	{
		dbQuery.where("created_on >= ?").bind(Wt::WDateTime::fromTimePoint(*filter.created_from));
	}
	if (filter.created_to.has_value())
	{
		dbQuery.where("created_on <= ?").bind(Wt::WDateTime::fromTimePoint(*filter.created_to));
	}
	if (filter.updated_from.has_value())
	{
		dbQuery.where("updated_on >= ?").bind(Wt::WDateTime::fromTimePoint(*filter.updated_from));
	}
	if (filter.updated_to.has_value())
	{
		dbQuery.where("updated_on <= ?").bind(Wt::WDateTime::fromTimePoint(*filter.updated_to));
	}
}

} // ns

namespace tb::db
{

TransactionItemRepository::TransactionItemRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{
}

tb::dto::DataResult<tb::dto::TransactionItem> TransactionItemRepository::GetOne(const std::string& guid) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::TransactionItem> result{};

	TB_LOG_CORE_TRC("TransactionItemRepository::GetOne - Fetching transaction item (GUID: {}).", guid);

	try
	{
		if (guid.empty())
		{
			error = true;
			errorMsg = "Transaction item identifier is required.";
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto itemPtr = dbSession->find<tb::dbo::TransactionItem>().where("guid = ?").bind(guid).resultValue();
			if (!itemPtr)
			{
				error = true;
				errorMsg = "The requested transaction item does not exist.";
				TB_LOG_CORE_WRN("TransactionItemRepository::GetOne - Item not found (GUID: {}).", guid);
			}
			else
			{
				result.data = MapToDto(itemPtr);
				TB_LOG_CORE_DBG("TransactionItemRepository::GetOne - Fetched item (GUID: {}).", result.data.guid);
			}

			trx.commit();
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching transaction item. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionItemRepository::GetOne - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching transaction item. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionItemRepository::GetOne - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::SlicedDataResult<tb::dto::TransactionItem> TransactionItemRepository::GetMany(
	const tb::dto::QueryTransactionItemCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::SlicedDataResult<tb::dto::TransactionItem> result{};
	result.offset = query.offset;

	TB_LOG_CORE_TRC(
		"TransactionItemRepository::GetMany - Fetching items (offset: {}, limit: {}, search: '{}').",
		query.offset,
		query.limit,
		query.search_term
	);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto findQuery = dbSession->find<tb::dbo::TransactionItem>();
		ApplyTransactionItemFilters(findQuery, query);

		findQuery.orderBy("created_on DESC, line_number ASC");
		if (query.limit > 0)
		{
			findQuery.limit(static_cast<int>(query.limit));
		}
		if (query.offset > 0)
		{
			findQuery.offset(static_cast<int>(query.offset));
		}

		auto items = findQuery.resultList();
		result.data.reserve(items.size());
		for (const auto& itemPtr : items)
		{
			result.data.push_back(MapToDto(itemPtr));
		}

		trx.commit();
		TB_LOG_CORE_DBG("TransactionItemRepository::GetMany - Fetched {} item(s).", result.data.size());
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching transaction items. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionItemRepository::GetMany - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching transaction items. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionItemRepository::GetMany - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data.clear();
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataCountResult TransactionItemRepository::Count(const tb::dto::QueryTransactionItemCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataCountResult result{};

	TB_LOG_CORE_TRC("TransactionItemRepository::Count - Counting transaction items.");

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto countQuery = dbSession->query<int>("SELECT COUNT(*) FROM transaction_item");
		ApplyTransactionItemFilters(countQuery, query);

		const int total = countQuery.resultValue();
		result.count = static_cast<std::uint64_t>(total);

		trx.commit();
		TB_LOG_CORE_DBG("TransactionItemRepository::Count - Total items: {}.", result.count);
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while counting transaction items. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionItemRepository::Count - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while counting transaction items. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionItemRepository::Count - Unexpected error: {}", e.what());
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