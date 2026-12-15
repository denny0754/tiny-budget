#ifndef TB_CORE_MODELS_DTO_PARTNER_HPP
#define TB_CORE_MODELS_DTO_PARTNER_HPP

#include "core/models/dto/Common.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace tb::dto
{

struct Partner
{
	std::string guid;
	std::string name1;
	std::string name2;
	std::string name3;

	std::string book_guid;
	std::string book_name;

	std::chrono::system_clock::time_point created_on{};
	std::chrono::system_clock::time_point updated_on{};
}; // st Partner

struct CreatePartnerCommand
{
	std::string name1;
	std::string name2{};
	std::string name3{};

	std::string book_guid;
}; // st CreatePartnerCommand

struct UpdatePartnerCommand
{
	std::string guid;
	std::string name1;
	std::string name2{};
	std::string name3{};
}; // st UpdatePartnerCommand

struct QueryPartnerCommand
{
	std::uint32_t offset{ 0 };
	std::uint32_t limit{ 50 };

	std::string search_term{};
	std::string book_guid{};
}; // st QueryPartnerCommand

} // ns tb::dto

#endif