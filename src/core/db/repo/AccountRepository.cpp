#include "core/db/repo/AccountRepository.hpp"
#include "core/models/dbo/User.hpp"

#include <Wt/Dbo/Dbo.h>

#include <exception>
#include <memory>
#include <string>
#include <utility>

namespace
{

std::string ResolveAccountTypeLabel(
	const Wt::Dbo::ptr<tb::dbo::AccountType>& type_ptr,
	const std::string& language_iso_code
)
{
	if (!type_ptr)
	{
		return {};
	}

	if (!language_iso_code.empty())
	{
		if (const auto localized = type_ptr->GetLocalizedText(language_iso_code);
			localized && !localized->GetLabel().empty())
		{
			return localized->GetLabel();
		}
	}

	if (const auto english = type_ptr->GetLocalizedText("en");
		english && !english->GetLabel().empty())
	{
		return english->GetLabel();
	}

	const auto& texts = type_ptr->GetLocalizedTexts();
	if (!texts.empty())
	{
		const auto first = *texts.begin();
		if (first && !first->GetLabel().empty())
		{
			return first->GetLabel();
		}
	}

	return type_ptr->GetCode();
}

tb::dto::Account MapAccount(
	const Wt::Dbo::ptr<tb::dbo::Account>& entity,
	const std::string& language_iso_code = {}
)
{
	tb::dto::Account dto{};
	dto.guid = entity.id();
	dto.name1 = entity->GetName1();
	dto.name2 = entity->GetName2();
	dto.name3 = entity->GetName3();

	if (const auto& book = entity->GetBook())
	{
		dto.book_guid = book.id();
		dto.book_name = book->GetName();
	}

	if (const auto& type = entity->GetType())
	{
		dto.account_type_guid = type.id();
		dto.account_type_code = type->GetCode();
		dto.account_type_label = ResolveAccountTypeLabel(type, language_iso_code);
	}

	if (entity->GetCreatedOn().isValid())
	{
		dto.created_on = entity->GetCreatedOn().toTimePoint();
	}
	if (entity->GetUpdatedOn().isValid())
	{
		dto.updated_on = entity->GetUpdatedOn().toTimePoint();
	}

	return dto;
}

} // ns

namespace tb::db
{

AccountRepository::AccountRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{
}

tb::dto::DataResult<tb::dto::Account> AccountRepository::Create(
	const tb::dto::CreateAccountCommand& data,
	const std::string& language_iso_code
)
{
	tb::dto::DataResult<tb::dto::Account> result{};

	if (data.book_guid.empty())
	{
		result.error = true;
		result.error_message = "Book identifier is required.";
		return result;
	}
	if (data.name1.empty())
	{
		result.error = true;
		result.error_message = "Account primary name is required.";
		return result;
	}
	if (data.account_type_guid.empty())
	{
		result.error = true;
		result.error_message = "Account type is required.";
		return result;
	}

	try
	{
		Wt::Dbo::Transaction transaction(*Session());

		Wt::Dbo::ptr<tb::dbo::Book> book;
		try
		{
			book = Session()->load<tb::dbo::Book>(data.book_guid);
		}
		catch (const Wt::Dbo::ObjectNotFoundException&)
		{
			result.error = true;
			result.error_message = "Book not found.";
			return result;
		}

		Wt::Dbo::ptr<tb::dbo::AccountType> accountType;
		try
		{
			accountType = Session()->load<tb::dbo::AccountType>(data.account_type_guid);
		}
		catch (const Wt::Dbo::ObjectNotFoundException&)
		{
			result.error = true;
			result.error_message = "Account type not found.";
			return result;
		}

		auto entity = std::make_unique<tb::dbo::Account>();
		entity->SetName1(data.name1);
		entity->SetName2(data.name2);
		entity->SetName3(data.name3);
		entity->SetBook(book);
		entity->SetType(accountType);

		const auto inserted = Session()->add(std::move(entity));
		Session()->flush();

		result.data = MapAccount(inserted, language_iso_code);
		transaction.commit();
	}
	catch (const std::exception& ex)
	{
		result.error = true;
		result.error_message = ex.what();
	}

	return result;
}

tb::dto::DataResult<tb::dto::Account> AccountRepository::Update(
	const tb::dto::UpdateAccountCommand& data,
	const std::string& language_iso_code
)
{
	tb::dto::DataResult<tb::dto::Account> result{};

	if (data.guid.empty())
	{
		result.error = true;
		result.error_message = "Account identifier is required.";
		return result;
	}
	if (data.name1.empty())
	{
		result.error = true;
		result.error_message = "Account primary name is required.";
		return result;
	}
	if (data.account_type_guid.empty())
	{
		result.error = true;
		result.error_message = "Account type is required.";
		return result;
	}

	try
	{
		Wt::Dbo::Transaction transaction(*Session());

		Wt::Dbo::ptr<tb::dbo::Account> entity;
		try
		{
			entity = Session()->load<tb::dbo::Account>(data.guid);
		}
		catch (const Wt::Dbo::ObjectNotFoundException&)
		{
			result.error = true;
			result.error_message = "Account not found.";
			return result;
		}

		Wt::Dbo::ptr<tb::dbo::AccountType> accountType;
		try
		{
			accountType = Session()->load<tb::dbo::AccountType>(data.account_type_guid);
		}
		catch (const Wt::Dbo::ObjectNotFoundException&)
		{
			result.error = true;
			result.error_message = "Account type not found.";
			return result;
		}

		entity.modify()->SetName1(data.name1);
		entity.modify()->SetName2(data.name2);
		entity.modify()->SetName3(data.name3);
		entity.modify()->SetType(accountType);

		Session()->flush();

		result.data = MapAccount(entity, language_iso_code);
		transaction.commit();
	}
	catch (const std::exception& ex)
	{
		result.error = true;
		result.error_message = ex.what();
	}

	return result;
}

tb::dto::EmptyDataResult AccountRepository::Delete(const std::string& guid)
{
	tb::dto::EmptyDataResult result{};

	if (guid.empty())
	{
		result.error = true;
		result.error_message = "Account identifier is required.";
		return result;
	}

	try
	{
		Wt::Dbo::Transaction transaction(*Session());

		Wt::Dbo::ptr<tb::dbo::Account> entity;
		try
		{
			entity = Session()->load<tb::dbo::Account>(guid);
		}
		catch (const Wt::Dbo::ObjectNotFoundException&)
		{
			result.error = true;
			result.error_message = "Account not found.";
			return result;
		}

		const auto referencingItems = Session()->find<tb::dbo::TransactionItem>()
			.where("account_guid = ?")
			.bind(guid)
			.resultList();
		if (!referencingItems.empty())
		{
			result.error = true;
			result.error_message = "Cannot delete an account referenced by existing transactions.";
			return result;
		}

		entity.remove();
		transaction.commit();
	}
	catch (const std::exception& ex)
	{
		result.error = true;
		result.error_message = ex.what();
	}

	return result;
}

tb::dto::DataResult<tb::dto::Account> AccountRepository::GetOne(
	const std::string& guid,
	const std::string& language_iso_code
) const
{
	tb::dto::DataResult<tb::dto::Account> result{};

	if (guid.empty())
	{
		result.error = true;
		result.error_message = "Account identifier is required.";
		return result;
	}

	try
	{
		Wt::Dbo::Transaction transaction(*Session());

		const auto entity = Session()->load<tb::dbo::Account>(guid);
		result.data = MapAccount(entity, language_iso_code);
		transaction.commit();
	}
	catch (const Wt::Dbo::ObjectNotFoundException&)
	{
		result.error = true;
		result.error_message = "Account not found.";
	}
	catch (const std::exception& ex)
	{
		result.error = true;
		result.error_message = ex.what();
	}

	return result;
}

tb::dto::SlicedDataResult<tb::dto::Account> AccountRepository::GetMany(
	const tb::dto::QueryAccountCommand& query
) const
{
	tb::dto::SlicedDataResult<tb::dto::Account> result{};
	result.offset = query.offset;

	try
	{
		Wt::Dbo::Transaction transaction(*Session());

		auto dboQuery = Session()->find<tb::dbo::Account>();
		if (!query.book_guid.empty())
		{
			dboQuery.where("book_guid = ?").bind(query.book_guid);
		}
		if (!query.account_type_guid.empty())
		{
			dboQuery.where("type_guid = ?").bind(query.account_type_guid);
		}
		if (!query.search_term.empty())
		{
			const std::string pattern = "%" + query.search_term + "%";
			dboQuery.where("(name1 LIKE ? OR name2 LIKE ? OR name3 LIKE ?)")
				.bind(pattern)
				.bind(pattern)
				.bind(pattern);
		}

		dboQuery.orderBy("name1 ASC, name2 ASC, name3 ASC");

		if (query.limit > 0)
		{
			dboQuery.limit(static_cast<int>(query.limit));
		}
		if (query.offset > 0)
		{
			dboQuery.offset(static_cast<int>(query.offset));
		}

		const auto entities = dboQuery.resultList();
		result.data.reserve(entities.size());
		for (const auto& entity : entities)
		{
			result.data.push_back(MapAccount(entity, query.language_iso_code));
		}

		transaction.commit();
	}
	catch (const std::exception& ex)
	{
		result.error = true;
		result.error_message = ex.what();
	}

	return result;
}

tb::dto::DataCountResult AccountRepository::Count(const tb::dto::QueryAccountCommand& query) const
{
	tb::dto::DataCountResult result{};

	try
	{
		Wt::Dbo::Transaction transaction(*Session());

		auto dboQuery = Session()->find<tb::dbo::Account>();
		if (!query.book_guid.empty())
		{
			dboQuery.where("book_guid = ?").bind(query.book_guid);
		}
		if (!query.account_type_guid.empty())
		{
			dboQuery.where("type_guid = ?").bind(query.account_type_guid);
		}
		if (!query.search_term.empty())
		{
			const std::string pattern = "%" + query.search_term + "%";
			dboQuery.where("(name1 LIKE ? OR name2 LIKE ? OR name3 LIKE ?)")
				.bind(pattern)
				.bind(pattern)
				.bind(pattern);
		}

		result.count = static_cast<std::uint64_t>(dboQuery.resultList().size());
		transaction.commit();
	}
	catch (const std::exception& ex)
	{
		result.error = true;
		result.error_message = ex.what();
	}

	return result;
}

} // ns tb::db