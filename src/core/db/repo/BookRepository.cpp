#include "core/db/repo/BookRepository.hpp"
#include "core/models/dbo/User.hpp"
#include "utils/Logger.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include <Wt/Dbo/Dbo.h>

namespace tb::db
{

BookRepository::BookRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{
}

tb::dto::DataResult<tb::dto::Book> BookRepository::Create(const tb::dto::CreateBookCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Book> result{};

	TB_LOG_CORE_TRC("BookRepository::Create - Creating book '{}'.", data.name);

	try
	{
		if (data.name.empty())
		{
			error = true;
			errorMsg = "Book name cannot be empty.";
			TB_LOG_CORE_WRN("BookRepository::Create - Validation failed: book name is empty.");
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto book = std::make_unique<tb::dbo::Book>();
			book->SetName(data.name);
			book->SetDescription(data.description);

			auto bookPtr = dbSession->add(std::move(book));
			trx.commit();

			result.data.guid = bookPtr->GetId();
			result.data.name = bookPtr->GetName();
			result.data.description = bookPtr->GetDescription();
			result.data.created_on = bookPtr->GetCreatedOn().toTimePoint();
			result.data.updated_on = bookPtr->GetUpdatedOn().toTimePoint();

			TB_LOG_CORE_INF("BookRepository::Create - Created book '{}' (GUID: {}).", result.data.name, result.data.guid);
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while creating book. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::Create - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while creating book. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::Create - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Book> BookRepository::Update(const tb::dto::UpdateBookCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Book> result{};

	TB_LOG_CORE_TRC("BookRepository::Update - Updating book (GUID: {}).", data.guid);

	try
	{
		if (data.name.empty())
		{
			error = true;
			errorMsg = "Book name cannot be empty.";
			TB_LOG_CORE_WRN("BookRepository::Update - Validation failed for GUID {}: book name is empty.", data.guid);
		}
		else
		{
			auto dbSession = Session();
			Wt::Dbo::Transaction trx{ *dbSession };

			auto bookPtr = dbSession->find<tb::dbo::Book>()
				.where("guid = ?")
				.bind(data.guid)
				.resultValue();

			if (!bookPtr)
			{
				error = true;
				errorMsg = "The requested book does not exist.";
				TB_LOG_CORE_WRN("BookRepository::Update - Book not found (GUID: {}).", data.guid);
			}
			else
			{
				auto book = bookPtr.modify();
				book->SetName(data.name);
				book->SetDescription(data.description);

				trx.commit();

				result.data.guid = bookPtr->GetId();
				result.data.name = bookPtr->GetName();
				result.data.description = bookPtr->GetDescription();
				result.data.created_on = bookPtr->GetCreatedOn().toTimePoint();
				result.data.updated_on = bookPtr->GetUpdatedOn().toTimePoint();

				TB_LOG_CORE_INF("BookRepository::Update - Updated book (GUID: {}).", result.data.guid);
			}
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while updating book. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::Update - Database error (GUID: {}): {}", data.guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while updating book. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::Update - Unexpected error (GUID: {}): {}", data.guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::EmptyDataResult BookRepository::Delete(const std::string& guid)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::EmptyDataResult result{};

	TB_LOG_CORE_TRC("BookRepository::Delete - Deleting book (GUID: {}).", guid);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto bookPtr = dbSession->find<tb::dbo::Book>()
			.where("guid = ?")
			.bind(guid)
			.resultValue();

		if (!bookPtr)
		{
			error = true;
			errorMsg = "The requested book does not exist.";
			TB_LOG_CORE_WRN("BookRepository::Delete - Book not found (GUID: {}).", guid);
		}
		else
		{
			bookPtr.remove();
			trx.commit();
			TB_LOG_CORE_INF("BookRepository::Delete - Deleted book (GUID: {}).", guid);
		}
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while deleting book. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::Delete - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while deleting book. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::Delete - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Book> BookRepository::GetOne(const std::string& guid) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Book> result{};

	TB_LOG_CORE_TRC("BookRepository::GetOne - Fetching book (GUID: {}).", guid);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto bookPtr = dbSession->find<tb::dbo::Book>()
			.where("guid = ?")
			.bind(guid)
			.resultValue();

		if (!bookPtr)
		{
			error = true;
			errorMsg = "The requested book does not exist.";
			TB_LOG_CORE_WRN("BookRepository::GetOne - Book not found (GUID: {}).", guid);
		}
		else
		{
			result.data.guid = bookPtr->GetId();
			result.data.name = bookPtr->GetName();
			result.data.description = bookPtr->GetDescription();
			result.data.created_on = bookPtr->GetCreatedOn().toTimePoint();
			result.data.updated_on = bookPtr->GetUpdatedOn().toTimePoint();

			TB_LOG_CORE_DBG("BookRepository::GetOne - Fetched book '{}' (GUID: {}).", result.data.name, result.data.guid);
		}

		trx.commit();
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching book. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::GetOne - Database error (GUID: {}): {}", guid, e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching book. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::GetOne - Unexpected error (GUID: {}): {}", guid, e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::SlicedDataResult<tb::dto::Book> BookRepository::GetMany(const tb::dto::QueryBookCommand& query) const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::SlicedDataResult<tb::dto::Book> result{};
	result.offset = query.offset;

	TB_LOG_CORE_TRC(
		"BookRepository::GetMany - Fetching books (offset: {}, limit: {}, search: '{}').",
		query.offset,
		query.limit,
		query.search_term
	);

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto findQuery = dbSession->find<tb::dbo::Book>();
		if (!query.search_term.empty())
		{
			const std::string pattern = "%" + query.search_term + "%";
			findQuery.where("name LIKE ? OR description LIKE ?")
				.bind(pattern)
				.bind(pattern);
		}

		auto books = findQuery
			.orderBy("created_on DESC")
			.limit(static_cast<int>(query.limit))
			.offset(static_cast<int>(query.offset))
			.resultList();

		result.data.reserve(books.size());
		for (const auto& bookPtr : books)
		{
			tb::dto::Book dto{};
			dto.guid = bookPtr->GetId();
			dto.name = bookPtr->GetName();
			dto.description = bookPtr->GetDescription();
			dto.created_on = bookPtr->GetCreatedOn().toTimePoint();
			dto.updated_on = bookPtr->GetUpdatedOn().toTimePoint();
			result.data.push_back(std::move(dto));
		}

		trx.commit();
		TB_LOG_CORE_DBG("BookRepository::GetMany - Fetched {} book(s).", result.data.size());
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while fetching books. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::GetMany - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while fetching books. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::GetMany - Unexpected error: {}", e.what());
	}

	if (error)
	{
		result.data.clear();
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataCountResult BookRepository::Count() const
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataCountResult result{};

	TB_LOG_CORE_TRC("BookRepository::Count - Counting total books.");

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		const int total = dbSession->query<int>("SELECT COUNT(*) FROM book");
		result.count = static_cast<std::uint64_t>(total);

		trx.commit();
		TB_LOG_CORE_DBG("BookRepository::Count - Total books: {}.", result.count);
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while counting books. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::Count - Database error: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occurred while counting books. Details: {}", e.what());
		TB_LOG_CORE_ERR("BookRepository::Count - Unexpected error: {}", e.what());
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