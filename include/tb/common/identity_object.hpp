#ifndef TB_COMMON_IDENTITY_OBJECT_HPP
#define TB_COMMON_IDENTITY_OBJECT_HPP

#include <tb/common/object.hpp>

#include <optional>
#include <string>

namespace tb::common
{

struct IdentityResultData
{
	std::string id;

	std::string first_name;

	std::string last_name;

	std::string email;

	std::string password_hash;
}; // st IdentityResultData

using IdentityResult = tb::common::ObjectResult<tb::common::IdentityResultData>;

struct IdentityRequestData
{
	std::optional<std::string> first_name;

	std::optional<std::string> last_name;

	std::optional<std::string> email;

	std::optional<std::string> password_hash;
}; // st IdentityRequestData

struct IdentitySearchData
{
	std::optional<FilterField<std::string>> first_name;

	std::optional<FilterField<std::string>> last_name;

	std::optional<FilterField<std::string>> email;

	tb::common::FilterLogicalOperator op;
}; // st IdentitySearchData

struct IdentityMessageData
{
	std::optional<tb::common::ObjectKeySearchData> key;

	std::optional<tb::common::IdentitySearchData> search;

	std::optional<tb::common::IdentityRequestData> data;

	std::optional<tb::common::ObjectPaginationMetadata> queryMetadata;
}; // st IdentityMessageData

} // ns tb::common

#endif