#ifndef TB_CORE_MODELS_DTO_TRANSACTION_ITEM_HPP
#define TB_CORE_MODELS_DTO_TRANSACTION_ITEM_HPP

#include "core/models/dto/Common.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace tb::dto
{

struct TransactionItem
{
	std::string guid{};
	std::string transaction_guid{};

	std::string book_guid{};
	std::string book_name{};

	std::string account_guid{};
	std::string account_name{};

	std::string partner_guid{};
	std::string partner_name{};

	std::string product_guid{};
	std::string product_name{};

	std::int32_t line_number{ 0 };
	double amount{ 0.0 };
	double quantity{ 0.0 };
	std::string memo{};

	std::chrono::system_clock::time_point created_on{};
	std::chrono::system_clock::time_point updated_on{};
}; // st TransactionItem

struct CreateTransactionItemCommand
{
	std::string account_guid{};
	std::string partner_guid{};
	std::string product_guid{};

	std::int32_t line_number{ 0 };
	double amount{ 0.0 };
	double quantity{ 0.0 };
	std::string memo{};
}; // st CreateTransactionItemCommand

struct UpdateTransactionItemCommand
{
	// Non-empty updates an existing item; empty creates a new item during transaction update.
	std::string guid{};

	std::string account_guid{};
	std::string partner_guid{};
	std::string product_guid{};

	std::int32_t line_number{ 0 };
	double amount{ 0.0 };
	double quantity{ 0.0 };
	std::string memo{};
}; // st UpdateTransactionItemCommand

struct QueryTransactionItemCommand
{
	std::string search_term{};
	std::string book_guid{};
	std::string transaction_guid{};
	std::string account_guid{};
	std::string partner_guid{};
	std::string product_guid{};

	std::optional<bool> has_product{};
	std::optional<std::int32_t> line_number{};
	std::optional<double> min_amount{};
	std::optional<double> max_amount{};
	std::optional<double> min_quantity{};
	std::optional<double> max_quantity{};

	std::optional<std::chrono::system_clock::time_point> created_from{};
	std::optional<std::chrono::system_clock::time_point> created_to{};
	std::optional<std::chrono::system_clock::time_point> updated_from{};
	std::optional<std::chrono::system_clock::time_point> updated_to{};

	std::uint32_t offset{ 0 };
	std::uint32_t limit{ 50 };
}; // st QueryTransactionItemCommand

} // ns tb::dto

#endif