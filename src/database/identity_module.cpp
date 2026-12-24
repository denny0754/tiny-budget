#include <tb/database/identity_module.hpp>

#include <tb/common/identity_object.hpp>

#include <duckdb.h>
#include <glaze/glaze.hpp>

namespace tb::db
{

IdentityModule::IdentityModule(
	tb::core::ModuleContext& module_ctx,
	tb::db::DatabaseContext& database_ctx
)
	: tb::core::Module(tb::core::ModuleId::IdentityModule, module_ctx)
	, m_dbContext(database_ctx)
{

}

void IdentityModule::OnAttach()
{
	GetRegistry()->RegisterObserver(tb::core::qmcs::kDbIdnRead, std::bind_front(&IdentityModule::OnIdentityRead, this));
	GetRegistry()->RegisterObserver(tb::core::qmcs::kDbIdnWrite, std::bind_front(&IdentityModule::OnIdentityWrite, this));
	GetRegistry()->RegisterObserver(tb::core::qmcs::kDbIdnQuery, std::bind_front(&IdentityModule::OnIdentityQuery, this));
	GetRegistry()->RegisterObserver(tb::core::qmcs::kDbIdnInsert, std::bind_front(&IdentityModule::OnIdentityInsert, this));
	GetRegistry()->RegisterObserver(tb::core::qmcs::kDbIdnDelete, std::bind_front(&IdentityModule::OnIdentityDelete, this));
}

void IdentityModule::OnDetach()
{

}

void IdentityModule::OnIdentityRead(const tb::core::Message& message)
{
	{
		std::unique_lock<std::mutex> lock(m_opsWaiter);

		tb::common::IdentityMessageBuffer buffer{};
		if (!tb::common::FromJson(buffer, message.GetBuffer()))
		{
			// Handle error
		}
		if (!buffer.key.has_value())
		{
			// Handle error
		}
		auto connection = m_dbContext.connectionPool->RequestConnection();
		duckdb_prepared_statement stmt;
		duckdb_result sqlResult;

		if (!duckdb_prepare(*connection, "SELECT SINGLE * FROM identity WHERE id eq $1;", &stmt))
		{
			// Handle error
		}

		duckdb_bind_varchar_length(stmt, 1, buffer.key.value().id.c_str(), 36);

		duckdb_execute_prepared(stmt, &sqlResult);

		duckdb_data_chunk dataChunk = duckdb_fetch_chunk(sqlResult);

		idx_t row_count = duckdb_data_chunk_get_size(dataChunk);

		if (row_count)
		{
			/*
				Note(https://duckdb.org/docs/2.0/clients/cpp)
					>> DuckDB's C++ API is internal. It is not guaranteed to be stable and can change without notice.
					>> If you would like to build an application on DuckDB, we recommend using the C API.
			*/

			// Get id column
			duckdb_vector idCol = duckdb_data_chunk_get_vector(dataChunk, 0);
			char* idData = (char*)duckdb_vector_get_data(idCol);
			uint64_t* idValidity = duckdb_vector_get_validity(idCol);
			duckdb_destroy_vector(&idCol);

			duckdb_vector fnCol = duckdb_data_chunk_get_vector(dataChunk, 1);
			char* fnData = (char*)duckdb_vector_get_data(fnCol);
			uint64_t* fnValidity = duckdb_vector_get_validity(fnCol);
			duckdb_destroy_vector(&fnCol);

			duckdb_vector lnCol = duckdb_data_chunk_get_vector(dataChunk, 2);
			char* lnData = (char*)duckdb_vector_get_data(lnCol);
			uint64_t* lnValidity = duckdb_vector_get_validity(lnCol);
			duckdb_destroy_vector(&lnCol);

			duckdb_vector emailCol = duckdb_data_chunk_get_vector(dataChunk, 3);
			char* emailData = (char*)duckdb_vector_get_data(emailCol);
			uint64_t* emailValidity = duckdb_vector_get_validity(emailCol);
			duckdb_destroy_vector(&emailCol);

			duckdb_vector cDateCol = duckdb_data_chunk_get_vector(dataChunk, 4);
			char* cDateData = (char*)duckdb_vector_get_data(cDateCol);
			uint64_t* cDateValidity = duckdb_vector_get_validity(cDateCol);
			duckdb_destroy_vector(&cDateCol);

			duckdb_vector uDateCol = duckdb_data_chunk_get_vector(dataChunk, 5);
			char* uDateData = (char*)duckdb_vector_get_data(uDateCol);
			uint64_t* uDateValidity = duckdb_vector_get_validity(uDateCol);
			duckdb_destroy_vector(&uDateCol);

			tb::common::IdentityObject data;

			data.id = idData[0];
			data.first_name = fnData[0];
			data.last_name = lnData[0];
			data.email = emailData[0];

			data.metadata__->id = idData[0];

			std::string cDataStr = std::string((char*)cDateData[0]);
			std::istringstream cDataStream;
			cDataStream.str(cDataStr);
			cDataStream >> std::chrono::parse("%Y-%m-%d %H:%M:%S", data.metadata__->created_on);

			std::string uDataStr = std::string((char*)uDateData[0]);
			std::istringstream uDataStream;
			uDataStream.str(uDataStr);
			uDataStream >> std::chrono::parse("%Y-%m-%d %H:%M:%S", data.metadata__->updated_on);

			duckdb_free(idData);
			duckdb_free(fnData);
			duckdb_free(lnData);
			duckdb_free(cDateData);
			duckdb_free(uDateData);
		}

		duckdb_destroy_prepare(&stmt);
		duckdb_destroy_result(&sqlResult);
		duckdb_destroy_data_chunk(&dataChunk);
	}
	//auto ec = glz::read_json(g, message.GetBuffer());
}

void IdentityModule::OnIdentityQuery(const tb::core::Message& message)
{

}

void IdentityModule::OnIdentityWrite(const tb::core::Message& message)
{

}

void IdentityModule::OnIdentityInsert(const tb::core::Message& message)
{

}

void IdentityModule::OnIdentityDelete(const tb::core::Message& message)
{

}


} // ns tb::db