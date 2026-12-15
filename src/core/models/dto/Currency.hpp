#ifndef TB_CORE_MODELS_DTO_CURRENCY_HPP
#define TB_CORE_MODELS_DTO_CURRENCY_HPP

#include "core/models/dto/Common.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace tb::dto
{

struct Currency
{
	std::string guid;
	std::string code;
	std::string symbol;
	std::int32_t decimal_places{ 2 };
	std::string label;

	std::chrono::system_clock::time_point created_on{};
	std::chrono::system_clock::time_point updated_on{};
}; // st Currency

struct QueryCurrencyCommand
{
	std::uint32_t offset{ 0 };
	std::uint32_t limit{ 50 };

	std::string search_term{};
	std::string language_iso_code{};
}; // st QueryCurrencyCommand

} // ns tb::dto

#endif