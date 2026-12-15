#include "core/db/repo/AccountTypeRepository.hpp"
#include "core/models/dbo/User.hpp"

#include <Wt/Dbo/Dbo.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <exception>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace
{

std::string ToLowerAscii(std::string value)
{
	std::transform(
		value.begin(),
		value.end(),
		value.begin(),
		[](unsigned char ch) { return static_cast<char>(std::tolower(ch)); }
	);
	return value;
}

bool ContainsCaseInsensitive(const std::string& haystack, const std::string& needle_lower)
{
	if (needle_lower.empty())
	{
		return true;
	}
	return ToLowerAscii(haystack).find(needle_lower) != std::string::npos;
}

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

tb::dto::AccountType MapAccountType(
	const Wt::Dbo::ptr<tb::dbo::AccountType>& entity,
	const std::string& language_iso_code
)
{
	tb::dto::AccountType dto{};
	dto.guid = entity.id();
	dto.code = entity->GetCode();
	dto.label = ResolveAccountTypeLabel(entity, language_iso_code);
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

AccountTypeRepository::AccountTypeRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{
}

tb::dto::DataResult<tb::dto::AccountType> AccountTypeRepository::GetOne(
	const std::string& guid,
	const std::string& language_iso_code
) const
{
	tb::dto::DataResult<tb::dto::AccountType> result{};
	if (guid.empty())
	{
		result.error = true;
		result.error_message = "Account type identifier is required.";
		return result;
	}

	try
	{
		Wt::Dbo::Transaction transaction(*Session());
		const auto entity = Session()->load<tb::dbo::AccountType>(guid);
		result.data = MapAccountType(entity, language_iso_code);
		transaction.commit();
	}
	catch (const Wt::Dbo::ObjectNotFoundException&)
	{
		result.error = true;
		result.error_message = "Account type not found.";
	}
	catch (const std::exception& ex)
	{
		result.error = true;
		result.error_message = ex.what();
	}

	return result;
}

tb::dto::SlicedDataResult<tb::dto::AccountType> AccountTypeRepository::GetMany(
	const tb::dto::QueryAccountTypeCommand& query
) const
{
	tb::dto::SlicedDataResult<tb::dto::AccountType> result{};
	result.offset = query.offset;

	try
	{
		Wt::Dbo::Transaction transaction(*Session());
		const auto entities = Session()->find<tb::dbo::AccountType>()
			.orderBy("code ASC")
			.resultList();

		// Filter in memory so search matches both code and resolved localized labels.
		const std::string needleLower = ToLowerAscii(query.search_term);
		std::vector<tb::dto::AccountType> matched;
		matched.reserve(entities.size());

		for (const auto& entity : entities)
		{
			tb::dto::AccountType dto = MapAccountType(entity, query.language_iso_code);
			if (ContainsCaseInsensitive(dto.code, needleLower) ||
				ContainsCaseInsensitive(dto.label, needleLower))
			{
				matched.push_back(std::move(dto));
			}
		}

		const std::size_t start = std::min<std::size_t>(query.offset, matched.size());
		const std::size_t end = (query.limit > 0)
			? std::min<std::size_t>(start + query.limit, matched.size())
			: matched.size();

		result.data.assign(
			std::make_move_iterator(matched.begin() + static_cast<std::ptrdiff_t>(start)),
			std::make_move_iterator(matched.begin() + static_cast<std::ptrdiff_t>(end))
		);

		transaction.commit();
	}
	catch (const std::exception& ex)
	{
		result.error = true;
		result.error_message = ex.what();
	}

	return result;
}

tb::dto::DataCountResult AccountTypeRepository::Count(const tb::dto::QueryAccountTypeCommand& query) const
{
	tb::dto::DataCountResult result{};

	try
	{
		Wt::Dbo::Transaction transaction(*Session());
		const auto entities = Session()->find<tb::dbo::AccountType>().resultList();

		const std::string needleLower = ToLowerAscii(query.search_term);
		std::uint64_t total = 0;

		for (const auto& entity : entities)
		{
			const std::string label = ResolveAccountTypeLabel(entity, query.language_iso_code);
			if (ContainsCaseInsensitive(entity->GetCode(), needleLower) ||
				ContainsCaseInsensitive(label, needleLower))
			{
				++total;
			}
		}

		result.count = total;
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