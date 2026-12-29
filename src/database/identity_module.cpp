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
	/*
		Note(https://duckdb.org/docs/2.0/clients/cpp)
			>> DuckDB's C++ API is internal. It is not guaranteed to be stable and can change without notice.
			>> If you would like to build an application on DuckDB, we recommend using the C API.
	*/
	{
		std::unique_lock<std::mutex> lock(m_opsWaiter);

		tb::common::IdentityMessageData requestBufferData{};
		tb::common::IdentityResult resultBufferData{};

		if (tb::common::ConvertFromJson(requestBufferData, message.GetBuffer()))
		{
			auto identityGuid = requestBufferData.key.value_or(tb::common::ObjectKeySearchData()).id;
			if (identityGuid.length() == 36)
			{
				auto dbCon = m_dbContext.connectionPool->RequestConnection();

				duckdb_prepared_statement sqlStmt;
				duckdb_result sqlResult;

				if (duckdb_prepare(*dbCon, "SELECT SINGLE * FROM identity WHERE id eq $1;", &sqlStmt) == DuckDBSuccess)
				{
					duckdb_bind_varchar_length(sqlStmt, 1, identityGuid.c_str(), 36);

					if (duckdb_execute_prepared(sqlStmt, &sqlResult) == DuckDBSuccess)
					{
						duckdb_data_chunk dataChunk = duckdb_fetch_chunk(sqlResult);

						idx_t rowCount = duckdb_data_chunk_get_size(dataChunk);

						if (rowCount)
						{
							duckdb_vector idCol = duckdb_data_chunk_get_vector(dataChunk, 0);
							char* idData = (char*)duckdb_vector_get_data(idCol);
							duckdb_destroy_vector(&idCol);

							duckdb_vector fnCol = duckdb_data_chunk_get_vector(dataChunk, 1);
							char* fnData = (char*)duckdb_vector_get_data(fnCol);
							duckdb_destroy_vector(&fnCol);

							duckdb_vector lnCol = duckdb_data_chunk_get_vector(dataChunk, 2);
							char* lnData = (char*)duckdb_vector_get_data(lnCol);
							duckdb_destroy_vector(&lnCol);

							duckdb_vector emailCol = duckdb_data_chunk_get_vector(dataChunk, 3);
							char* emailData = (char*)duckdb_vector_get_data(emailCol);
							duckdb_destroy_vector(&emailCol);

							duckdb_vector passCol = duckdb_data_chunk_get_vector(dataChunk, 3);
							char* passData = (char*)duckdb_vector_get_data(passCol);
							duckdb_destroy_vector(&passCol);

							duckdb_vector cDateCol = duckdb_data_chunk_get_vector(dataChunk, 4);
							char* cDateData = (char*)duckdb_vector_get_data(cDateCol);
							duckdb_destroy_vector(&cDateCol);

							duckdb_vector uDateCol = duckdb_data_chunk_get_vector(dataChunk, 5);
							char* uDateData = (char*)duckdb_vector_get_data(uDateCol);
							duckdb_destroy_vector(&uDateCol);

							resultBufferData.data.id = idData[0];
							resultBufferData.data.first_name = fnData[0];
							resultBufferData.data.last_name = lnData[0];
							resultBufferData.data.email = emailData[0];
							resultBufferData.data.password_hash = passData[0];

							resultBufferData.metadata = tb::common::ObjectMetadata();
							resultBufferData.metadata->id = idData[0];

							std::string cDataStr = std::string((char*)cDateData[0]);
							std::istringstream cDataStream;
							cDataStream.str(cDataStr);
							cDataStream >> std::chrono::parse("%Y-%m-%d %H:%M:%S", resultBufferData.metadata->created_on);

							std::string uDataStr = std::string((char*)uDateData[0]);
							std::istringstream uDataStream;
							uDataStream.str(uDataStr);
							uDataStream >> std::chrono::parse("%Y-%m-%d %H:%M:%S", resultBufferData.metadata->updated_on);

							duckdb_free(idData);
							duckdb_free(fnData);
							duckdb_free(lnData);
							duckdb_free(cDateData);
							duckdb_free(uDateData);
						}

						duckdb_destroy_data_chunk(&dataChunk);
					}
				}
				else
				{
					// Handle error
				}

				duckdb_destroy_prepare(&sqlStmt);
				duckdb_destroy_result(&sqlResult);
			}
			else
			{
				resultBufferData.error.errorCode = tb::common::ObjectErrorType::InvalidSearchKey;
			}
		}
		else
		{
			resultBufferData.error.errorCode = tb::common::ObjectErrorType::InvalidRequestData;
		}

		std::string outMsgBuf;
		if (!tb::common::ConvertToJson(resultBufferData, outMsgBuf))
		{
			//TODO: what happens if this fails? If it fails, we could set outMsgBuf to a constant error message.
		}


		tb::core::Message outMessage = tb::core::Message(
			tb::core::ModuleId::IdentityModule,
			outMsgBuf,
			message.GetCorrelationId()
		);

		GetModuleContext().event_bus.PutMessage(tb::core::qmcs::kDbIdnResultData, outMessage);
	}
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