#ifndef TB_CORE_MODELS_DTO_ACCOUNT_HPP
#define TB_CORE_MODELS_DTO_ACCOUNT_HPP

#include "core/models/dto/Common.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace tb::dto
{

struct Account
{
	std::string guid;
	std::string name1;
	std::string name2;
	std::string name3;
	std::string book_guid;
	std::string book_name;
	std::string account_type_guid;
	std::string account_type_code;
	std::string account_type_label;
	std::chrono::system_clock::time_point created_on{};
	std::chrono::system_clock::time_point updated_on{};
}; // st Account

struct CreateAccountCommand
{
	std::string book_guid;
	std::string name1;
	std::string name2;
	std::string name3;
	std::string account_type_guid;
}; // st CreateAccountCommand

struct UpdateAccountCommand
{
	std::string guid;
	std::string name1;
	std::string name2;
	std::string name3;
	std::string account_type_guid;
}; // st UpdateAccountCommand

struct QueryAccountCommand
{
	std::string book_guid;
	std::string account_type_guid;
	std::string search_term;
	std::string language_iso_code;
	std::uint32_t offset{ 0 };
	std::uint32_t limit{ 0 };
}; // st QueryAccountCommand

} // ns tb::dto

#endif