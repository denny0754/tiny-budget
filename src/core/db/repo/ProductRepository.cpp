#include "core/db/repo/ProductRepository.hpp"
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

std::string FormatPartnerName(const tb::dbo::Partner& partner)
{
	std::string fullName = partner.GetName1();
	if (!partner.GetName2().empty())
	{
		if (!fullName.empty()) fullName += ' ';
		fullName += partner.GetName2();
	}
	if (!partner.GetName3().empty())
	{
		if (!fullName.empty()) fullName += ' ';
		fullName += partner.GetName3();
	}
	return fullName;
}

tb::dto::Product MapToDto(const Wt::Dbo::ptr<tb::dbo::Product>& productPtr)
{
	tb::dto::Product dto{};
	dto.guid = productPtr->GetId();
	dto.name = productPtr->GetName();
	dto.description = productPtr->GetDescription();
	dto.depth_level = productPtr->GetDepth();
	dto.is_leaf = productPtr->IsLeaf();
	dto.price = productPtr->GetPrice();

	if (productPtr->GetValidFrom().isValid())
	{
		dto.valid_from = productPtr->GetValidFrom().toTimePoint();
	}
	if (productPtr->GetValidTo().isValid())
	{
		dto.valid_to = productPtr->GetValidTo().toTimePoint();
	}

	if (const auto& book = productPtr->GetBook())
	{
		dto.book_guid = book.id();
		dto.book_name = book->GetName();
	}
	if (const auto& currency = productPtr->GetCurrency())
	{
		dto.currency_guid = currency.id();
		dto.currency_code = currency->GetCode();
		dto.currency_symbol = currency->GetSymbol();
	}
	if (const auto& partner = productPtr->GetPartner())
	{
		dto.partner_guid = partner.id();
		dto.partner_name = FormatPartnerName(*partner);
	}
	if (const auto& parent = productPtr->GetParent())
	{
		dto.parent_guid = parent.id();
		dto.parent_name = parent->GetName();
	}
	if (const auto& replacedBy = productPtr->GetReplacedBy())
	{
		dto.replaced_by_guid = replacedBy.id();
		dto.replaced_by_name = replacedBy->GetName();
	}

	dto.created_on = productPtr->GetCreatedOn().toTimePoint();
	dto.updated_on = productPtr->GetUpdatedOn().toTimePoint();
	return dto;
}

template<typename QueryType>
void ApplyProductFilters(QueryType& dbQuery, const tb::dto::QueryProductCommand& filter)
{
	if (!filter.search_term.empty())
	{
		const std::string pattern = "%" + filter.search_term + "%";
		dbQuery.where("(name LIKE ? OR description LIKE ?)")
			.bind(pattern)
			.bind(pattern);
	}
	if (!filter.book_guid.empty())
	{
		dbQuery.where("book_guid = ?").bind(filter.book_guid);
	}
	if (!filter.currency_guid.empty())
	{
		dbQuery.where("currency_guid = ?").bind(filter.currency_guid);
	}
	if (!filter.partner_guid.empty())
	{
		dbQuery.where("partner_guid = ?").bind(filter.partner_guid);
	}
	if (filter.root_only)
	{
		dbQuery.where("parent_guid IS NULL");
	}
	else if (!filter.parent_guid.empty())
	{
		dbQuery.where("parent_guid = ?").bind(filter.parent_guid);
	}
	if (!filter.replaced_by_guid.empty())
	{
		dbQuery.where("replaced_by_guid = ?").bind(filter.replaced_by_guid);
	}
	if (filter.depth_level.has_value())
	{
		dbQuery.where("depth_level = ?").bind(*filter.depth_level);
	}
	if (filter.is_leaf.has_value())
	{
		dbQuery.where("is_leaf = ?").bind(*filter.is_leaf);
	}
	if (filter.min_price.has_value())
	{
		dbQuery.where("price >= ?").bind(*filter.min_price);
	}
	if (filter.max_price.has_value())
	{
		dbQuery.where("price <= ?").bind(*filter.max_price);
	}
	if (filter.valid_at.has_value())
	{
		const Wt::WDateTime targetTime = Wt::WDateTime::fromTimePoint(*filter.valid_at);
		dbQuery.where("valid_from <= ? AND valid_to >= ?")
			.bind(targetTime)
			.bind(targetTime);
	}
}

// Cascades depth adjustments down the subtree when a node is reparented.
void UpdateDescendantDepths(
	Wt::Dbo::Session& session,
	const std::string& parentGuid,
	std::int32_t parentDepth)
{
	auto children = session.find<tb::dbo::Product>()
		.where("parent_guid = ?")
		.bind(parentGuid)
		.resultList();

	for (auto& childPtr : children)
	{
		const std::int32_t childDepth = parentDepth + 1;
		childPtr.modify()->SetDepth(childDepth);
		UpdateDescendantDepths(session, childPtr->GetId(), childDepth);
	}
}

} // ns

namespace tb::db
{

ProductRepository::ProductRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{
}

tb::dto::DataResult<tb::dto::Product> ProductRepository::Create(const tb::dto::CreateProductCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Product> result{};

	TB_LOG_CORE_TRC("ProductRepository::Create - Creating product '{}'.", data.name);

	try
	{
		const auto emptyTime = std::chrono::system_clock::time_point{};
		if (data.name.empty())
		{
			error = true;
			errorMsg = "Product name cannot be empty.";
		}
		else if (data.book_guid.empty())
		{
			error = true;
			errorMsg = "Book is required.";
		}
		else if (data.currency_guid.empty())
		{
			error = true;
			errorMsg = "Currency is required.";
		}
		else if (data.partner_guid.empty())
		{
			error = true;
			errorMsg = "Partner is required.";
		}
		else if (data.valid_from == emptyTime || data.valid_to == emptyTime)
		{
			error = true;
			errorMsg = "Validity start and end dates are required.";
		}
		else if (data.valid_from > data.valid_to)
		{
			error = true;
			errorMsg = "Valid from date cannot be after valid to date.";
		}
		else if (data.price < 0.0)
		{
			error = true;
			errorMsg = "Product price cannot be negative.";
		}

		if (error)
		{
			TB_LOG_CORE_WRN("ProductRepository::Create - Validation failed: {}", errorMsg);
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto bookPtr = dbSession->find<tb::dbo::Book>().where("guid = ?").bind(data.book_guid).resultValue();
			auto currencyPtr = dbSession->find<tb::dbo::Currency>().where("guid = ?").bind(data.currency_guid).resultValue();
			auto partnerPtr = dbSession->find<tb::dbo::Partner>().where("guid = ?").bind(data.partner_guid).resultValue();

			Wt::Dbo::ptr<tb::dbo::Product> parentPtr{};
			if (!data.parent_guid.empty())
			{
				parentPtr = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(data.parent_guid).resultValue();
			}

			Wt::Dbo::ptr<tb::dbo::Product> replacedByPtr{};
			if (!data.replaced_by_guid.empty())
			{
				replacedByPtr = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(data.replaced_by_guid).resultValue();
			}

			if (!bookPtr)
			{
				error = true;
				errorMsg = "The selected book does not exist.";
			}
			else if (!currencyPtr)
			{
				error = true;
				errorMsg = "The selected currency does not exist.";
			}
			else if (!partnerPtr)
			{
				error = true;
				errorMsg = "The selected partner does not exist.";
			}
			else if (!data.parent_guid.empty() && !parentPtr)
			{
				error = true;
				errorMsg = "The selected parent product does not exist.";
			}
			else if (parentPtr && parentPtr->GetBook().id() != bookPtr.id())
			{
				error = true;
				errorMsg = "Parent product must belong to the same book.";
			}
			else if (!data.replaced_by_guid.empty() && !replacedByPtr)
			{
				error = true;
				errorMsg = "The replacement product does not exist.";
			}
			else if (replacedByPtr && replacedByPtr->GetBook().id() != bookPtr.id())
			{
				error = true;
				errorMsg = "Replacement product must belong to the same book.";
			}
			else
			{
				const std::int32_t depth = parentPtr ? (parentPtr->GetDepth() + 1) : 0;
				if (parentPtr && parentPtr->IsLeaf())
				{
					parentPtr.modify()->MarkAsLeaf(false);
				}

				auto product = std::make_unique<tb::dbo::Product>();
				product->SetName(data.name);
				product->SetDescription(data.description);
				product->SetDepth(depth);
				product->MarkAsLeaf(true);
				product->SetValidFrom(Wt::WDateTime::fromTimePoint(data.valid_from));
				product->SetValidTo(Wt::WDateTime::fromTimePoint(data.valid_to));
				product->SetPrice(data.price);
				product->SetBook(bookPtr);
				product->SetCurrency(currencyPtr);
				product->SetPartner(partnerPtr);
				product->SetParent(parentPtr);
				product->SetReplaceBy(replacedByPtr);

				auto productPtr = dbSession->add(std::move(product));
				trx.commit();

				// Re-open read transaction so MapToDto can resolve related DBO pointers cleanly.
				Wt::Dbo::Transaction readTrx{ *dbSession };
				result.data = MapToDto(productPtr);
				readTrx.commit();

				TB_LOG_CORE_INF("ProductRepository::Create - Created product '{}' (GUID: {}).", result.data.name, result.data.guid);
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while creating product. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::Create - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while creating product. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::Create - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Product> ProductRepository::Update(const tb::dto::UpdateProductCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Product> result{};

	TB_LOG_CORE_TRC("ProductRepository::Update - Updating product (GUID: {}).", data.guid);

	try
	{
		const auto emptyTime = std::chrono::system_clock::time_point{};
		if (data.name.empty())
		{
			error = true;
			errorMsg = "Product name cannot be empty.";
		}
		else if (data.currency_guid.empty())
		{
			error = true;
			errorMsg = "Currency is required.";
		}
		else if (data.partner_guid.empty())
		{
			error = true;
			errorMsg = "Partner is required.";
		}
		else if (data.valid_from == emptyTime || data.valid_to == emptyTime)
		{
			error = true;
			errorMsg = "Validity start and end dates are required.";
		}
		else if (data.valid_from > data.valid_to)
		{
			error = true;
			errorMsg = "Valid from date cannot be after valid to date.";
		}
		else if (data.price < 0.0)
		{
			error = true;
			errorMsg = "Product price cannot be negative.";
		}
		else if (!data.parent_guid.empty() && data.parent_guid == data.guid)
		{
			error = true;
			errorMsg = "A product cannot be its own parent.";
		}
		else if (!data.replaced_by_guid.empty() && data.replaced_by_guid == data.guid)
		{
			error = true;
			errorMsg = "A product cannot replace itself.";
		}

		if (error)
		{
			TB_LOG_CORE_WRN("ProductRepository::Update - Validation failed (GUID: {}): {}", data.guid, errorMsg);
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto productPtr = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(data.guid).resultValue();
			if (!productPtr)
			{
				error = true;
				errorMsg = "The requested product does not exist.";
			}
			else
			{
				const std::string bookId = productPtr->GetBook().id();
				auto currencyPtr = dbSession->find<tb::dbo::Currency>().where("guid = ?").bind(data.currency_guid).resultValue();
				auto partnerPtr = dbSession->find<tb::dbo::Partner>().where("guid = ?").bind(data.partner_guid).resultValue();

				Wt::Dbo::ptr<tb::dbo::Product> newParentPtr{};
				if (!data.parent_guid.empty())
				{
					newParentPtr = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(data.parent_guid).resultValue();
				}

				Wt::Dbo::ptr<tb::dbo::Product> replacedByPtr{};
				if (!data.replaced_by_guid.empty())
				{
					replacedByPtr = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(data.replaced_by_guid).resultValue();
				}

				// Prevent assigning one of this product's descendants as its new parent.
				bool hasCycle = false;
				for (auto cursor = newParentPtr; cursor; cursor = cursor->GetParent())
				{
					if (cursor.id() == data.guid)
					{
						hasCycle = true;
						break;
					}
				}

				if (!currencyPtr)
				{
					error = true;
					errorMsg = "The selected currency does not exist.";
				}
				else if (!partnerPtr)
				{
					error = true;
					errorMsg = "The selected partner does not exist.";
				}
				else if (!data.parent_guid.empty() && !newParentPtr)
				{
					error = true;
					errorMsg = "The selected parent product does not exist.";
				}
				else if (newParentPtr && newParentPtr->GetBook().id() != bookId)
				{
					error = true;
					errorMsg = "Parent product must belong to the same book.";
				}
				else if (hasCycle)
				{
					error = true;
					errorMsg = "Cannot assign a descendant product as parent.";
				}
				else if (!data.replaced_by_guid.empty() && !replacedByPtr)
				{
					error = true;
					errorMsg = "The replacement product does not exist.";
				}
				else if (replacedByPtr && replacedByPtr->GetBook().id() != bookId)
				{
					error = true;
					errorMsg = "Replacement product must belong to the same book.";
				}
				else
				{
					const auto oldParentPtr = productPtr->GetParent();
					const std::string oldParentId = oldParentPtr ? oldParentPtr.id() : std::string{};
					const std::string newParentId = newParentPtr ? newParentPtr.id() : std::string{};
					const std::int32_t oldDepth = productPtr->GetDepth();
					const std::int32_t newDepth = newParentPtr ? (newParentPtr->GetDepth() + 1) : 0;

					auto product = productPtr.modify();
					product->SetName(data.name);
					product->SetDescription(data.description);
					product->SetDepth(newDepth);
					product->SetValidFrom(Wt::WDateTime::fromTimePoint(data.valid_from));
					product->SetValidTo(Wt::WDateTime::fromTimePoint(data.valid_to));
					product->SetPrice(data.price);
					product->SetCurrency(currencyPtr);
					product->SetPartner(partnerPtr);
					product->SetParent(newParentPtr);
					product->SetReplaceBy(replacedByPtr);

					if (oldParentId != newParentId)
					{
						if (newParentPtr && newParentPtr->IsLeaf())
						{
							newParentPtr.modify()->MarkAsLeaf(false);
						}

						if (oldParentPtr)
						{
							const int remainingChildren = dbSession->query<int>(
								"SELECT COUNT(*) FROM product WHERE parent_guid = ? AND guid <> ?"
							).bind(oldParentId).bind(data.guid);

							if (remainingChildren == 0)
							{
								oldParentPtr.modify()->MarkAsLeaf(true);
							}
						}
					}

					if (newDepth != oldDepth)
					{
						UpdateDescendantDepths(*dbSession, data.guid, newDepth);
					}

					trx.commit();

					Wt::Dbo::Transaction readTrx{ *dbSession };
					result.data = MapToDto(productPtr);
					readTrx.commit();

					TB_LOG_CORE_INF("ProductRepository::Update - Updated product (GUID: {}).", result.data.guid);
				}
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while updating product. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::Update - Database error (GUID: {}): {}", data.guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while updating product. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::Update - Unexpected error (GUID: {}): {}", data.guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::EmptyDataResult ProductRepository::Delete(const std::string& guid)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::EmptyDataResult result{};

	TB_LOG_CORE_TRC("ProductRepository::Delete - Deleting product (GUID: {}).", guid);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto productPtr = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(guid).resultValue();
		if (!productPtr)
		{
			error = true;
			errorMsg = "The requested product does not exist.";
			TB_LOG_CORE_WRN("ProductRepository::Delete - Product not found (GUID: {}).", guid);
		}
		else
		{
			const int childCount = dbSession->query<int>("SELECT COUNT(*) FROM product WHERE parent_guid = ?")
				.bind(guid);

			if (childCount > 0)
			{
				error = true;
				errorMsg = "Cannot delete a product that still has child products.";
				TB_LOG_CORE_WRN("ProductRepository::Delete - Product (GUID: {}) has {} child(ren).", guid, childCount);
			}
			else
			{
				auto parentPtr = productPtr->GetParent();
				const std::string parentId = parentPtr ? parentPtr.id() : std::string{};

				productPtr.remove();

				if (parentPtr)
				{
					const int remainingSiblings = dbSession->query<int>("SELECT COUNT(*) FROM product WHERE parent_guid = ?")
						.bind(parentId);

					if (remainingSiblings == 0)
					{
						parentPtr.modify()->MarkAsLeaf(true);
					}
				}

				trx.commit();
				TB_LOG_CORE_INF("ProductRepository::Delete - Deleted product (GUID: {}).", guid);
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while deleting product. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::Delete - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while deleting product. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::Delete - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Product> ProductRepository::GetOne(const std::string& guid) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Product> result{};

	TB_LOG_CORE_TRC("ProductRepository::GetOne - Fetching product (GUID: {}).", guid);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto productPtr = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(guid).resultValue();
		if (!productPtr)
		{
			error = true;
			errorMsg = "The requested product does not exist.";
			TB_LOG_CORE_WRN("ProductRepository::GetOne - Product not found (GUID: {}).", guid);
		}
		else
		{
			result.data = MapToDto(productPtr);
			TB_LOG_CORE_DBG("ProductRepository::GetOne - Fetched product '{}' (GUID: {}).", result.data.name, result.data.guid);
		}

		trx.commit();
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching product. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::GetOne - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching product. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::GetOne - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::SlicedDataResult<tb::dto::Product> ProductRepository::GetMany(const tb::dto::QueryProductCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::SlicedDataResult<tb::dto::Product> result{};
	result.offset = query.offset;

	TB_LOG_CORE_TRC(
		"ProductRepository::GetMany - Fetching products (offset: {}, limit: {}, search: '{}').",
		query.offset,
		query.limit,
		query.search_term
	);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto findQuery = dbSession->find<tb::dbo::Product>();
		ApplyProductFilters(findQuery, query);

		auto products = findQuery
			.orderBy("created_on DESC")
			.limit(static_cast<int>(query.limit))
			.offset(static_cast<int>(query.offset))
			.resultList();

		result.data.reserve(products.size());
		for (const auto& productPtr : products)
		{
			result.data.push_back(MapToDto(productPtr));
		}

		trx.commit();
		TB_LOG_CORE_DBG("ProductRepository::GetMany - Fetched {} product(s).", result.data.size());
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching products. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::GetMany - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching products. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::GetMany - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data.clear();
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataCountResult ProductRepository::Count(const tb::dto::QueryProductCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataCountResult result{};

	TB_LOG_CORE_TRC("ProductRepository::Count - Counting products.");

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto countQuery = dbSession->query<int>("SELECT COUNT(*) FROM product");
		ApplyProductFilters(countQuery, query);

		const int total = countQuery.resultValue();
		result.count = static_cast<std::uint64_t>(total);

		trx.commit();
		TB_LOG_CORE_DBG("ProductRepository::Count - Total products: {}.", result.count);
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while counting products. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::Count - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while counting products. Details: {}", e.what());
		TB_LOG_CORE_ERR("ProductRepository::Count - Unexpected error: {}", e.what());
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