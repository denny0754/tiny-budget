#ifndef TB_CORE_MODELS_DTO_TRANSACTION_HPP
#define TB_CORE_MODELS_DTO_TRANSACTION_HPP

#include "core/models/dto/Common.hpp"
#include "core/models/dto/TransactionItem.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tb::dto
{

struct Transaction
{
	std::string guid{};

	std::string book_guid{};
	std::string book_name{};

	std::string currency_guid{};
	std::string currency_code{};
	std::string currency_symbol{};

	std::chrono::system_clock::time_point posted_date{};
	std::chrono::system_clock::time_point recorded_at{};

	std::string description{};
	std::string notes{};

	std::vector<tb::dto::TransactionItem> items{};

	std::chrono::system_clock::time_point created_on{};
	std::chrono::system_clock::time_point updated_on{};
}; // st Transaction

struct CreateTransactionCommand
{
	std::string book_guid{};
	std::string currency_guid{};

	std::chrono::system_clock::time_point posted_date{};
	std::chrono::system_clock::time_point recorded_at{};

	std::string description{};
	std::string notes{};

	std::vector<tb::dto::CreateTransactionItemCommand> items{};

	// Optional contra account: when set, the repository appends a balancing counter-entry.
	std::string offset_account_guid{};
	std::string offset_partner_guid{};
	std::string offset_product_guid{};
	std::string offset_memo{};
}; // st CreateTransactionCommand

struct UpdateTransactionCommand
{
	std::string guid{};
	std::string currency_guid{};

	std::chrono::system_clock::time_point posted_date{};
	std::chrono::system_clock::time_point recorded_at{};

	std::string description{};
	std::string notes{};

	std::vector<tb::dto::UpdateTransactionItemCommand> items{};

	// Optional contra account: when set, the repository appends a balancing counter-entry.
	std::string offset_account_guid{};
	std::string offset_partner_guid{};
	std::string offset_product_guid{};
	std::string offset_memo{};
}; // st UpdateTransactionCommand

struct QueryTransactionCommand
{
	std::string search_term{};
	std::string book_guid{};
	std::string currency_guid{};

	std::string account_guid{};
	std::string partner_guid{};
	std::string product_guid{};

	std::optional<double> min_amount{};
	std::optional<double> max_amount{};

	std::optional<std::chrono::system_clock::time_point> posted_date_from{};
	std::optional<std::chrono::system_clock::time_point> posted_date_to{};
	std::optional<std::chrono::system_clock::time_point> recorded_at_from{};
	std::optional<std::chrono::system_clock::time_point> recorded_at_to{};
	std::optional<std::chrono::system_clock::time_point> created_from{};
	std::optional<std::chrono::system_clock::time_point> created_to{};
	std::optional<std::chrono::system_clock::time_point> updated_from{};
	std::optional<std::chrono::system_clock::time_point> updated_to{};

	std::uint32_t offset{ 0 };
	std::uint32_t limit{ 50 };
}; // st QueryTransactionCommand

} // ns tb::dto

#endif