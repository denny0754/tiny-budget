#ifndef TB_COMMON_IDENTITY_OBJECT_HPP
#define TB_COMMON_IDENTITY_OBJECT_HPP

#include <tb/common/object.hpp>

#include <optional>
#include <string>

namespace tb::common
{

struct IdentityObject
{
	std::optional<tb::common::ObjectMetadata> metadata__ = std::nullopt;

	std::string id;

	std::string first_name;

	std::string last_name;

	std::string email;

	std::string password_hash;
}; // st IdentityObject

struct IdentityData
{
	std::optional<std::string> first_name;

	std::optional<std::string> last_name;

	std::optional<std::string> email;

	std::optional<std::string> password_hash;
}; // st IdentityData

struct IdentitySearch
{
	std::optional<FilterField<std::string>> first_name;

	std::optional<FilterField<std::string>> last_name;

	std::optional<FilterField<std::string>> email;

	tb::common::FilterLogicalOperator op;
};

struct IdentityMessageBuffer
{
	std::optional<tb::common::ObjectKeySearch> key;

	std::optional<tb::common::IdentityData> data;

	std::optional<tb::common::IdentitySearch> search;

	std::optional<tb::common::ObjectPaginationMetadata> queryMetadata;
}; // st IdentityMessageBuffer

} // ns tb::common

#endif