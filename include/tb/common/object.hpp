#ifndef TB_COMMON_OBJECT_HPP
#define TB_COMMON_OBJECT_HPP

#include <tb/common/object_error.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <glaze/glaze.hpp>

namespace tb::common
{

struct ObjectMetadata
{
	std::string id;

	std::chrono::system_clock::time_point created_on;

	std::chrono::system_clock::time_point updated_on;
}; // st ObjectMetadata

template<class ObjectType>
struct ObjectResult
{
	std::optional<tb::common::ObjectMetadata> metadata = std::nullopt;

	ObjectType data;

	ObjectErrorData error;
}; // st ObjectResult

struct ObjectKeySearchData
{
	std::string id{};
}; // ns ObjectKeySearch

enum class FilterMode
{
	Include,
	Exclude
}; // ec FilterMode

enum class FilterComparisonOperator
{
	Eq, // Equal
	Ne, // Not Equal
	Lt, // Less Than
	Le, // Less Then or Equal To
	Gt, // Greater Then
	Ge, // Greater Then or Equal To
	In  // In
}; // ec FilterOperator

enum class FilterLogicalOperator
{
	And,
	Or,
}; // ec FilterLogicalOperator

//IMPORTANT: This is enough at the moment.
//			 When calls gets more complex, we should implement
//			 a filter builder, groups of filters and use logical
//			 operators for more affinity of the filter.
//			 Right now, it only filters one group for each field of an object.
template<class FieldType>
struct FilterField
{
	FilterMode mode = FilterMode::Include;
	FilterComparisonOperator op = FilterComparisonOperator::Eq;
	std::variant<FieldType, std::vector<FieldType>> value;
}; // st FieldSearch

struct ObjectPaginationMetadata
{
	std::uint32_t page{ 0 };

	std::uint32_t offset{ 0 };

	std::uint32_t size{ 100 };
}; // st ObjectPaginationMetadata

template<class ObjectType>
static bool ConvertToJson(ObjectType obj, std::string& buffer)
{
	auto ec = glz::write_json(obj, buffer);
	return !ec;
}

template<class ObjectType>
static bool ConvertFromJson(ObjectType& obj, const std::string& buffer)
{
	auto ec = glz::read_json(obj, buffer);
	return !ec;
}

} // ns tb::common

#endif