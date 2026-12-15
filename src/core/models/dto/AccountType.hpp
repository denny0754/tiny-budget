#ifndef TB_CORE_MODELS_DTO_ACCOUNT_TYPE_HPP
#define TB_CORE_MODELS_DTO_ACCOUNT_TYPE_HPP

#include "core/models/dto/Common.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace tb::dto
{

struct AccountType
{
	std::string guid;
	std::string code;
	std::string label;
	std::chrono::system_clock::time_point created_on{};
	std::chrono::system_clock::time_point updated_on{};
}; // st AccountType

struct QueryAccountTypeCommand
{
	std::string search_term;
	std::string language_iso_code;
	std::uint32_t offset{ 0 };
	std::uint32_t limit{ 0 };
}; // st QueryAccountTypeCommand

} // ns tb::dto

#endif