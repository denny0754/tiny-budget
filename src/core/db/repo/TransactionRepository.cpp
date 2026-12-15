#include "core/db/repo/TransactionRepository.hpp"
#include "core/models/dbo/User.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <Wt/Dbo/Dbo.h>

namespace
{

struct NormalizedItemInput
{
	std::string guid{};
	std::string account_guid{};
	std::string partner_guid{};
	std::string product_guid{};
	std::int32_t line_number{ 0 };
	double amount{ 0.0 };
	double quantity{ 0.0 };
	std::string memo{};
};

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

tb::dto::TransactionItem MapItemToDto(const Wt::Dbo::ptr<tb::dbo::TransactionItem>& itemPtr)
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

tb::dto::Transaction MapToDto(
	Wt::Dbo::Session& session,
	const Wt::Dbo::ptr<tb::dbo::Transaction>& trxPtr)
{
	tb::dto::Transaction dto{};
	dto.guid = trxPtr->GetId();
	dto.description = trxPtr->GetDescription();
	dto.notes = trxPtr->GetNotes();

	if (trxPtr->GetPostedOn().isValid())
	{
		dto.posted_date = Wt::WDateTime(trxPtr->GetPostedOn()).toTimePoint();
	}
	if (trxPtr->GetRecordedAt().isValid())
	{
		dto.recorded_at = trxPtr->GetRecordedAt().toTimePoint();
	}
	if (trxPtr->GetCreatedOn().isValid())
	{
		dto.created_on = trxPtr->GetCreatedOn().toTimePoint();
	}
	if (trxPtr->GetUpdatedOn().isValid())
	{
		dto.updated_on = trxPtr->GetUpdatedOn().toTimePoint();
	}

	if (const auto& book = trxPtr->GetBook())
	{
		dto.book_guid = book.id();
		dto.book_name = book->GetName();
	}
	if (const auto& currency = trxPtr->GetCurrency())
	{
		dto.currency_guid = currency.id();
		dto.currency_code = currency->GetCode();
		dto.currency_symbol = currency->GetSymbol();
	}

	const auto items = session.find<tb::dbo::TransactionItem>()
		.where("transaction_guid = ?")
		.bind(dto.guid)
		.orderBy("line_number ASC, created_on ASC")
		.resultList();

	dto.items.reserve(items.size());
	for (const auto& itemPtr : items)
	{
		dto.items.push_back(MapItemToDto(itemPtr));
	}

	return dto;
}

// Normalizes item lines, synthesizes the balancing contra line when offset_account_guid is set,
// and enforces the zero-sum double-entry invariant in integer minor currency units.
bool PrepareAndValidateDoubleEntry(
	std::vector<NormalizedItemInput>& items,
	const std::string& offsetAccountGuid,
	const std::string& offsetPartnerGuid,
	const std::string& offsetProductGuid,
	const std::string& offsetMemo,
	int decimalPlaces,
	std::string& errorMsg)
{
	if (items.empty())
	{
		errorMsg = "At least one transaction item is required.";
		return false;
	}

	const int clampedDecimals = std::max(0, decimalPlaces);
	const double scale = std::pow(10.0, clampedDecimals);

	std::int32_t maxLineNumber = 0;
	for (const auto& item : items)
	{
		maxLineNumber = std::max(maxLineNumber, item.line_number);
	}

	std::int64_t netMinorUnits = 0;
	for (auto& item : items)
	{
		if (item.account_guid.empty())
		{
			errorMsg = "Account is required for every transaction item.";
			return false;
		}
		if (item.partner_guid.empty())
		{
			errorMsg = "Partner is required for every transaction item.";
			return false;
		}
		if (!std::isfinite(item.amount) || !std::isfinite(item.quantity))
		{
			errorMsg = "Transaction item amount and quantity must be finite numbers.";
			return false;
		}

		const std::int64_t itemMinor = std::llround(item.amount * scale);
		if (itemMinor == 0)
		{
			errorMsg = "Transaction item amount cannot be zero.";
			return false;
		}

		if (item.line_number <= 0)
		{
			item.line_number = ++maxLineNumber;
		}

		netMinorUnits += itemMinor;
	}

	if (!offsetAccountGuid.empty())
	{
		if (netMinorUnits == 0)
		{
			errorMsg = "Cannot generate an offset entry for an already balanced transaction.";
			return false;
		}

		const std::string resolvedPartner = !offsetPartnerGuid.empty()
			? offsetPartnerGuid
			: items.front().partner_guid;

		NormalizedItemInput offsetItem{};
		offsetItem.account_guid = offsetAccountGuid;
		offsetItem.partner_guid = resolvedPartner;
		offsetItem.product_guid = offsetProductGuid;
		offsetItem.line_number = ++maxLineNumber;
		offsetItem.amount = -static_cast<double>(netMinorUnits) / scale;
		offsetItem.quantity = 0.0;
		offsetItem.memo = !offsetMemo.empty() ? offsetMemo : items.front().memo;

		items.push_back(std::move(offsetItem));
		netMinorUnits = 0;
	}

	if (items.size() < 2)
	{
		errorMsg = "Double-entry requires at least two transaction items.";
		return false;
	}

	if (netMinorUnits != 0)
	{
		errorMsg = "Transaction items must balance to zero (double-entry invariant violated).";
		return false;
	}

	return true;
}

template<typename QueryType>
void ApplyTransactionFilters(QueryType& dbQuery, const tb::dto::QueryTransactionCommand& filter)
{
	if (!filter.search_term.empty())
	{
		const std::string pattern = "%" + filter.search_term + "%";
		dbQuery.where("(description LIKE ? OR notes LIKE ?)")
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
	if (filter.posted_date_from.has_value())
	{
		const Wt::WDate fromDate = Wt::WDateTime::fromTimePoint(*filter.posted_date_from).date();
		dbQuery.where("posted_date >= ?").bind(fromDate);
	}
	if (filter.posted_date_to.has_value())
	{
		const Wt::WDate toDate = Wt::WDateTime::fromTimePoint(*filter.posted_date_to).date();
		dbQuery.where("posted_date <= ?").bind(toDate);
	}
	if (filter.recorded_at_from.has_value())
	{
		dbQuery.where("recorded_at >= ?").bind(Wt::WDateTime::fromTimePoint(*filter.recorded_at_from));
	}
	if (filter.recorded_at_to.has_value())
	{
		dbQuery.where("recorded_at <= ?").bind(Wt::WDateTime::fromTimePoint(*filter.recorded_at_to));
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

	const bool hasItemFilter =
		!filter.account_guid.empty() ||
		!filter.partner_guid.empty() ||
		!filter.product_guid.empty() ||
		filter.min_amount.has_value() ||
		filter.max_amount.has_value();

	if (hasItemFilter)
	{
		// Quote "transaction" because TRANSACTION is a reserved keyword in SQLite.
		std::string existsSql = R"(EXISTS (SELECT 1 FROM transaction_item ti WHERE ti.transaction_guid = "transaction".guid)";
		if (!filter.account_guid.empty())
		{
			existsSql += " AND ti.account_guid = ?";
		}
		if (!filter.partner_guid.empty())
		{
			existsSql += " AND ti.partner_guid = ?";
		}
		if (!filter.product_guid.empty())
		{
			existsSql += " AND ti.product_guid = ?";
		}
		if (filter.min_amount.has_value())
		{
			existsSql += " AND ti.amount >= ?";
		}
		if (filter.max_amount.has_value())
		{
			existsSql += " AND ti.amount <= ?";
		}
		existsSql += ")";

		dbQuery.where(existsSql);
		if (!filter.account_guid.empty())
		{
			dbQuery.bind(filter.account_guid);
		}
		if (!filter.partner_guid.empty())
		{
			dbQuery.bind(filter.partner_guid);
		}
		if (!filter.product_guid.empty())
		{
			dbQuery.bind(filter.product_guid);
		}
		if (filter.min_amount.has_value())
		{
			dbQuery.bind(*filter.min_amount);
		}
		if (filter.max_amount.has_value())
		{
			dbQuery.bind(*filter.max_amount);
		}
	}
}

} // ns

namespace tb::db
{

TransactionRepository::TransactionRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{
}

tb::dto::DataResult<tb::dto::Transaction> TransactionRepository::Create(const tb::dto::CreateTransactionCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Transaction> result{};

	TB_LOG_CORE_TRC("TransactionRepository::Create - Creating transaction '{}'.", data.description);

	try
	{
		const auto emptyTime = std::chrono::system_clock::time_point{};
		if (data.book_guid.empty())
		{
			error = true;
			errorMsg = "Book is required.";
		}
		else if (data.currency_guid.empty())
		{
			error = true;
			errorMsg = "Currency is required.";
		}
		else if (data.posted_date == emptyTime)
		{
			error = true;
			errorMsg = "Posted date is required.";
		}
		else if (data.description.empty())
		{
			error = true;
			errorMsg = "Transaction description cannot be empty.";
		}

		if (error)
		{
			TB_LOG_CORE_WRN("TransactionRepository::Create - Validation failed: {}", errorMsg);
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto bookPtr = dbSession->find<tb::dbo::Book>().where("guid = ?").bind(data.book_guid).resultValue();
			auto currencyPtr = dbSession->find<tb::dbo::Currency>().where("guid = ?").bind(data.currency_guid).resultValue();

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
			else
			{
				std::vector<NormalizedItemInput> normalizedItems;
				normalizedItems.reserve(data.items.size() + 1);
				for (const auto& item : data.items)
				{
					normalizedItems.push_back(NormalizedItemInput{
						.account_guid = item.account_guid,
						.partner_guid = item.partner_guid,
						.product_guid = item.product_guid,
						.line_number = item.line_number,
						.amount = item.amount,
						.quantity = item.quantity,
						.memo = item.memo
						});
				}

				if (!PrepareAndValidateDoubleEntry(
					normalizedItems,
					data.offset_account_guid,
					data.offset_partner_guid,
					data.offset_product_guid,
					data.offset_memo,
					currencyPtr->GetDecimalPlaces(),
					errorMsg))
				{
					error = true;
				}
				else
				{
					const std::string bookId = bookPtr.id();
					std::vector<Wt::Dbo::ptr<tb::dbo::Account>> accounts(normalizedItems.size());
					std::vector<Wt::Dbo::ptr<tb::dbo::Partner>> partners(normalizedItems.size());
					std::vector<Wt::Dbo::ptr<tb::dbo::Product>> products(normalizedItems.size());

					for (std::size_t i = 0; i < normalizedItems.size(); ++i)
					{
						const auto& item = normalizedItems[i];
						accounts[i] = dbSession->find<tb::dbo::Account>().where("guid = ?").bind(item.account_guid).resultValue();
						partners[i] = dbSession->find<tb::dbo::Partner>().where("guid = ?").bind(item.partner_guid).resultValue();

						if (!item.product_guid.empty())
						{
							products[i] = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(item.product_guid).resultValue();
						}

						if (!accounts[i])
						{
							error = true;
							errorMsg = "The selected account does not exist.";
							break;
						}
						if (accounts[i]->GetBook().id() != bookId)
						{
							error = true;
							errorMsg = "Account must belong to the same book as the transaction.";
							break;
						}
						if (!partners[i])
						{
							error = true;
							errorMsg = "The selected partner does not exist.";
							break;
						}
						if (partners[i]->GetBook().id() != bookId)
						{
							error = true;
							errorMsg = "Partner must belong to the same book as the transaction.";
							break;
						}
						if (!item.product_guid.empty() && !products[i])
						{
							error = true;
							errorMsg = "The selected product does not exist.";
							break;
						}
						if (products[i] && products[i]->GetBook().id() != bookId)
						{
							error = true;
							errorMsg = "Product must belong to the same book as the transaction.";
							break;
						}
					}

					if (!error)
					{
						const Wt::WDate postedDate = Wt::WDateTime::fromTimePoint(data.posted_date).date();
						const Wt::WDateTime recordedAt = (data.recorded_at != emptyTime)
							? Wt::WDateTime::fromTimePoint(data.recorded_at)
							: Wt::WDateTime::currentDateTime();

						auto transaction = std::make_unique<tb::dbo::Transaction>();
						transaction->SetPostedOn(postedDate);
						transaction->SetRecorded(recordedAt);
						transaction->SetDescription(data.description);
						transaction->SetNotes(data.notes);
						transaction->SetCurrency(currencyPtr);
						transaction->SetBook(bookPtr);

						auto trxPtr = dbSession->add(std::move(transaction));

						for (std::size_t i = 0; i < normalizedItems.size(); ++i)
						{
							const auto& item = normalizedItems[i];
							auto itemEntity = std::make_unique<tb::dbo::TransactionItem>();
							itemEntity->SetLineNumber(item.line_number);
							itemEntity->SetAmount(item.amount);
							itemEntity->SetQuantity(item.quantity);
							itemEntity->SetMemo(item.memo);
							itemEntity->SetTransaction(trxPtr);
							itemEntity->SetAccount(accounts[i]);
							itemEntity->SetPartner(partners[i]);
							itemEntity->SetProduct(products[i]);
							itemEntity->SetBook(bookPtr);

							dbSession->add(std::move(itemEntity));
						}

						trx.commit();

						Wt::Dbo::Transaction readTrx{ *dbSession };
						result.data = MapToDto(*dbSession, trxPtr);
						readTrx.commit();

						TB_LOG_CORE_INF("TransactionRepository::Create - Created transaction (GUID: {}).", result.data.guid);
					}
				}
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while creating transaction. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::Create - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while creating transaction. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::Create - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Transaction> TransactionRepository::Update(const tb::dto::UpdateTransactionCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Transaction> result{};

	TB_LOG_CORE_TRC("TransactionRepository::Update - Updating transaction (GUID: {}).", data.guid);

	try
	{
		const auto emptyTime = std::chrono::system_clock::time_point{};
		if (data.guid.empty())
		{
			error = true;
			errorMsg = "Transaction identifier is required.";
		}
		else if (data.currency_guid.empty())
		{
			error = true;
			errorMsg = "Currency is required.";
		}
		else if (data.posted_date == emptyTime)
		{
			error = true;
			errorMsg = "Posted date is required.";
		}
		else if (data.description.empty())
		{
			error = true;
			errorMsg = "Transaction description cannot be empty.";
		}

		if (error)
		{
			TB_LOG_CORE_WRN("TransactionRepository::Update - Validation failed (GUID: {}): {}", data.guid, errorMsg);
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto trxPtr = dbSession->find<tb::dbo::Transaction>().where("guid = ?").bind(data.guid).resultValue();
			if (!trxPtr)
			{
				error = true;
				errorMsg = "The requested transaction does not exist.";
			}
			else
			{
				auto currencyPtr = dbSession->find<tb::dbo::Currency>().where("guid = ?").bind(data.currency_guid).resultValue();
				if (!currencyPtr)
				{
					error = true;
					errorMsg = "The selected currency does not exist.";
				}
				else
				{
					std::vector<NormalizedItemInput> normalizedItems;
					normalizedItems.reserve(data.items.size() + 1);
					for (const auto& item : data.items)
					{
						normalizedItems.push_back(NormalizedItemInput{
							.guid = item.guid,
							.account_guid = item.account_guid,
							.partner_guid = item.partner_guid,
							.product_guid = item.product_guid,
							.line_number = item.line_number,
							.amount = item.amount,
							.quantity = item.quantity,
							.memo = item.memo
							});
					}

					if (!PrepareAndValidateDoubleEntry(
						normalizedItems,
						data.offset_account_guid,
						data.offset_partner_guid,
						data.offset_product_guid,
						data.offset_memo,
						currencyPtr->GetDecimalPlaces(),
						errorMsg))
					{
						error = true;
					}
					else
					{
						auto bookPtr = trxPtr->GetBook();
						const std::string bookId = bookPtr.id();

						const auto existingItems = dbSession->find<tb::dbo::TransactionItem>()
							.where("transaction_guid = ?")
							.bind(data.guid)
							.resultList();

						std::unordered_map<std::string, Wt::Dbo::ptr<tb::dbo::TransactionItem>> existingByGuid;
						existingByGuid.reserve(existingItems.size());
						for (const auto& existing : existingItems)
						{
							existingByGuid.emplace(existing.id(), existing);
						}

						if (!data.offset_account_guid.empty() && !normalizedItems.empty() && normalizedItems.back().guid.empty())
						{
							std::unordered_set<std::string> explicitGuids;
							for (const auto& item : normalizedItems)
							{
								if (!item.guid.empty())
								{
									explicitGuids.insert(item.guid);
								}
							}

							for (const auto& [existingGuid, existingPtr] : existingByGuid)
							{
								if (explicitGuids.find(existingGuid) == explicitGuids.end() &&
									existingPtr->GetAccount().id() == data.offset_account_guid)
								{
									normalizedItems.back().guid = existingGuid;
									break;
								}
							}
						}

						std::vector<Wt::Dbo::ptr<tb::dbo::Account>> accounts(normalizedItems.size());
						std::vector<Wt::Dbo::ptr<tb::dbo::Partner>> partners(normalizedItems.size());
						std::vector<Wt::Dbo::ptr<tb::dbo::Product>> products(normalizedItems.size());

						for (std::size_t i = 0; i < normalizedItems.size(); ++i)
						{
							const auto& item = normalizedItems[i];
							if (!item.guid.empty() && existingByGuid.find(item.guid) == existingByGuid.end())
							{
								error = true;
								errorMsg = "Transaction item does not belong to this transaction.";
								break;
							}

							accounts[i] = dbSession->find<tb::dbo::Account>().where("guid = ?").bind(item.account_guid).resultValue();
							partners[i] = dbSession->find<tb::dbo::Partner>().where("guid = ?").bind(item.partner_guid).resultValue();

							if (!item.product_guid.empty())
							{
								products[i] = dbSession->find<tb::dbo::Product>().where("guid = ?").bind(item.product_guid).resultValue();
							}

							if (!accounts[i])
							{
								error = true;
								errorMsg = "The selected account does not exist.";
								break;
							}
							if (accounts[i]->GetBook().id() != bookId)
							{
								error = true;
								errorMsg = "Account must belong to the same book as the transaction.";
								break;
							}
							if (!partners[i])
							{
								error = true;
								errorMsg = "The selected partner does not exist.";
								break;
							}
							if (partners[i]->GetBook().id() != bookId)
							{
								error = true;
								errorMsg = "Partner must belong to the same book as the transaction.";
								break;
							}
							if (!item.product_guid.empty() && !products[i])
							{
								error = true;
								errorMsg = "The selected product does not exist.";
								break;
							}
							if (products[i] && products[i]->GetBook().id() != bookId)
							{
								error = true;
								errorMsg = "Product must belong to the same book as the transaction.";
								break;
							}
						}

						if (!error)
						{
							const Wt::WDate postedDate = Wt::WDateTime::fromTimePoint(data.posted_date).date();
							Wt::WDateTime recordedAt = trxPtr->GetRecordedAt();
							if (data.recorded_at != emptyTime)
							{
								recordedAt = Wt::WDateTime::fromTimePoint(data.recorded_at);
							}
							else if (!recordedAt.isValid())
							{
								recordedAt = Wt::WDateTime::currentDateTime();
							}

							auto modTrx = trxPtr.modify();
							modTrx->SetPostedOn(postedDate);
							modTrx->SetRecorded(recordedAt);
							modTrx->SetDescription(data.description);
							modTrx->SetNotes(data.notes);
							modTrx->SetCurrency(currencyPtr);

							// Update matched existing items in place, insert new ones, and delete removed ones.
							std::unordered_set<std::string> retainedGuids;
							retainedGuids.reserve(normalizedItems.size());

							for (std::size_t i = 0; i < normalizedItems.size(); ++i)
							{
								const auto& item = normalizedItems[i];
								if (!item.guid.empty())
								{
									auto existingPtr = existingByGuid.at(item.guid);
									auto modItem = existingPtr.modify();
									modItem->SetLineNumber(item.line_number);
									modItem->SetAmount(item.amount);
									modItem->SetQuantity(item.quantity);
									modItem->SetMemo(item.memo);
									modItem->SetAccount(accounts[i]);
									modItem->SetPartner(partners[i]);
									modItem->SetProduct(products[i]);
									retainedGuids.insert(item.guid);
								}
								else
								{
									auto newItem = std::make_unique<tb::dbo::TransactionItem>();
									newItem->SetLineNumber(item.line_number);
									newItem->SetAmount(item.amount);
									newItem->SetQuantity(item.quantity);
									newItem->SetMemo(item.memo);
									newItem->SetTransaction(trxPtr);
									newItem->SetAccount(accounts[i]);
									newItem->SetPartner(partners[i]);
									newItem->SetProduct(products[i]);
									newItem->SetBook(bookPtr);

									dbSession->add(std::move(newItem));
								}
							}

							for (auto& [existingGuid, existingPtr] : existingByGuid)
							{
								if (retainedGuids.find(existingGuid) == retainedGuids.end())
								{
									existingPtr.remove();
								}
							}

							trx.commit();

							Wt::Dbo::Transaction readTrx{ *dbSession };
							result.data = MapToDto(*dbSession, trxPtr);
							readTrx.commit();

							TB_LOG_CORE_INF("TransactionRepository::Update - Updated transaction (GUID: {}).", result.data.guid);
						}
					}
				}
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while updating transaction. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::Update - Database error (GUID: {}): {}", data.guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while updating transaction. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::Update - Unexpected error (GUID: {}): {}", data.guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::EmptyDataResult TransactionRepository::Delete(const std::string& guid)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::EmptyDataResult result{};

	TB_LOG_CORE_TRC("TransactionRepository::Delete - Deleting transaction (GUID: {}).", guid);

	try
	{
		if (guid.empty())
		{
			error = true;
			errorMsg = "Transaction identifier is required.";
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto trxPtr = dbSession->find<tb::dbo::Transaction>().where("guid = ?").bind(guid).resultValue();
			if (!trxPtr)
			{
				error = true;
				errorMsg = "The requested transaction does not exist.";
				TB_LOG_CORE_WRN("TransactionRepository::Delete - Transaction not found (GUID: {}).", guid);
			}
			else
			{
				auto items = dbSession->find<tb::dbo::TransactionItem>()
					.where("transaction_guid = ?")
					.bind(guid)
					.resultList();

				for (auto& itemPtr : items)
				{
					itemPtr.remove();
				}

				trxPtr.remove();
				trx.commit();
				TB_LOG_CORE_INF("TransactionRepository::Delete - Deleted transaction (GUID: {}).", guid);
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while deleting transaction. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::Delete - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while deleting transaction. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::Delete - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Transaction> TransactionRepository::GetOne(const std::string& guid) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Transaction> result{};

	TB_LOG_CORE_TRC("TransactionRepository::GetOne - Fetching transaction (GUID: {}).", guid);

	try
	{
		if (guid.empty())
		{
			error = true;
			errorMsg = "Transaction identifier is required.";
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto trxPtr = dbSession->find<tb::dbo::Transaction>().where("guid = ?").bind(guid).resultValue();
			if (!trxPtr)
			{
				error = true;
				errorMsg = "The requested transaction does not exist.";
				TB_LOG_CORE_WRN("TransactionRepository::GetOne - Transaction not found (GUID: {}).", guid);
			}
			else
			{
				result.data = MapToDto(*dbSession, trxPtr);
				TB_LOG_CORE_DBG("TransactionRepository::GetOne - Fetched transaction (GUID: {}).", result.data.guid);
			}

			trx.commit();
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching transaction. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::GetOne - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching transaction. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::GetOne - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::SlicedDataResult<tb::dto::Transaction> TransactionRepository::GetMany(
	const tb::dto::QueryTransactionCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::SlicedDataResult<tb::dto::Transaction> result{};
	result.offset = query.offset;

	TB_LOG_CORE_TRC(
		"TransactionRepository::GetMany - Fetching transactions (offset: {}, limit: {}, search: '{}').",
		query.offset,
		query.limit,
		query.search_term
	);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto findQuery = dbSession->find<tb::dbo::Transaction>();
		ApplyTransactionFilters(findQuery, query);

		findQuery.orderBy("posted_date DESC, recorded_at DESC, created_on DESC");
		if (query.limit > 0)
		{
			findQuery.limit(static_cast<int>(query.limit));
		}
		if (query.offset > 0)
		{
			findQuery.offset(static_cast<int>(query.offset));
		}

		auto transactions = findQuery.resultList();
		result.data.reserve(transactions.size());
		for (const auto& trxPtr : transactions)
		{
			result.data.push_back(MapToDto(*dbSession, trxPtr));
		}

		trx.commit();
		TB_LOG_CORE_DBG("TransactionRepository::GetMany - Fetched {} transaction(s).", result.data.size());
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching transactions. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::GetMany - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching transactions. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::GetMany - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data.clear();
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataCountResult TransactionRepository::Count(const tb::dto::QueryTransactionCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataCountResult result{};

	TB_LOG_CORE_TRC("TransactionRepository::Count - Counting transactions.");

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto countQuery = dbSession->query<int>(R"(SELECT COUNT(*) FROM "transaction")");
		ApplyTransactionFilters(countQuery, query);

		const int total = countQuery.resultValue();
		result.count = static_cast<std::uint64_t>(total);

		trx.commit();
		TB_LOG_CORE_DBG("TransactionRepository::Count - Total transactions: {}.", result.count);
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while counting transactions. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::Count - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while counting transactions. Details: {}", e.what());
		TB_LOG_CORE_ERR("TransactionRepository::Count - Unexpected error: {}", e.what());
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