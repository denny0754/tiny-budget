#ifndef TB_CORE_MODELS_DTO_BOOK_HPP
#define TB_CORE_MODELS_DTO_BOOK_HPP

#include "core/models/dto/Common.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace tb::dto
{

struct Book
{
	std::string guid;

	std::string name;

	std::string description;

	std::chrono::system_clock::time_point created_on;

	std::chrono::system_clock::time_point updated_on;
}; // st Book

struct CreateBookCommand
{
	std::string name;

	std::string description;
}; // st CreateBookCommand

struct UpdateBookCommand
{
	std::string guid;

	std::string name;

	std::string description;
}; // st UpdateBookCommand

struct QueryBookCommand
{
	std::uint32_t offset{ 0 };

	std::uint32_t limit{ 50 };

	std::string search_term{};
}; // st BookQuery

} // ns tb::dto

#endif