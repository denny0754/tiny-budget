#ifndef TB_CORE_MODELS_DTO_PRODUCT_HPP
#define TB_CORE_MODELS_DTO_PRODUCT_HPP

#include "core/models/dto/Common.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace tb::dto
{

struct Product
{
	std::string guid;
	std::string name;
	std::string description;

	std::int32_t depth_level{ 0 };
	bool is_leaf{ true };

	std::chrono::system_clock::time_point valid_from{};
	std::chrono::system_clock::time_point valid_to{};
	double price{ 0.0 };

	std::string book_guid;
	std::string book_name;

	std::string currency_guid;
	std::string currency_code;
	std::string currency_symbol;

	std::string partner_guid;
	std::string partner_name;

	std::string parent_guid;
	std::string parent_name;

	std::string replaced_by_guid;
	std::string replaced_by_name;

	std::chrono::system_clock::time_point created_on{};
	std::chrono::system_clock::time_point updated_on{};
}; // st Product

struct CreateProductCommand
{
	std::string name;
	std::string description;

	std::chrono::system_clock::time_point valid_from{};
	std::chrono::system_clock::time_point valid_to{};
	double price{ 0.0 };

	std::string book_guid;
	std::string currency_guid;
	std::string partner_guid;

	std::string parent_guid{};
	std::string replaced_by_guid{};
}; // st CreateProductCommand

struct UpdateProductCommand
{
	std::string guid;
	std::string name;
	std::string description;

	std::chrono::system_clock::time_point valid_from{};
	std::chrono::system_clock::time_point valid_to{};
	double price{ 0.0 };

	std::string currency_guid;
	std::string partner_guid;

	std::string parent_guid{};
	std::string replaced_by_guid{};
}; // st UpdateProductCommand

struct QueryProductCommand
{
	std::uint32_t offset{ 0 };
	std::uint32_t limit{ 50 };

	std::string search_term{};
	std::string book_guid{};
	std::string currency_guid{};
	std::string partner_guid{};
	std::string parent_guid{};
	bool root_only{ false };
	std::string replaced_by_guid{};

	std::optional<std::int32_t> depth_level{};
	std::optional<bool> is_leaf{};
	std::optional<double> min_price{};
	std::optional<double> max_price{};
	std::optional<std::chrono::system_clock::time_point> valid_at{};
}; // st QueryProductCommand

} // ns tb::dto

#endif