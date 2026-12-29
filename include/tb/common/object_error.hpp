#ifndef TB_COMMON_OBJECT_ERROR_HPP
#define TB_COMMON_OBJECT_ERROR_HPP

#include <string>
#include <unordered_map>

namespace tb::common
{

enum class ObjectErrorType
{
	NoError,
	InvalidRequestData,
	RecordNotFound,
	InvalidSearchKey,
};

struct ObjectErrorData
{
	ObjectErrorType errorCode = ObjectErrorType::NoError;

	std::string errorMessage{};
};

} // ns tb::common

#endif