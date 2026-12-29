find_package(fmt CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(duckdb CONFIG REQUIRED)
find_package(glaze CONFIG REQUIRED)
find_package(Boost CONFIG REQUIRED)

include("${PROJECT_SOURCE_DIR}/cmake/Platform.cmake")
include("${PROJECT_SOURCE_DIR}/cmake/Flatbuffers.cmake")

add_library(
	tbm-core-lib
	STATIC
	"core/event_bus.cpp"
	"core/message.cpp"
	"core/observer_registry.cpp"
	"core/thread_pool.cpp"
)
target_include_directories(tbm-core-lib PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(tbm-core-lib PUBLIC cxx_std_23)
if(MSVC)
  target_compile_options(tbm-core-lib PRIVATE /W4)
else()
  target_compile_options(tbm-core-lib PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(
	tbm-core-lib
	PUBLIC
	fmt::fmt
	spdlog::spdlog
)

add_library(
	tbm-db-lib
	STATIC
	"database/database_module.cpp"
	"database/connection_pool.cpp"
	"database/identity_module.cpp"
)
target_include_directories(tbm-db-lib PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(tbm-db-lib PUBLIC cxx_std_23)
if(MSVC)
  target_compile_options(tbm-db-lib PRIVATE /W4)
else()
  target_compile_options(tbm-db-lib PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(
	tbm-db-lib
	PUBLIC
	fmt::fmt
	spdlog::spdlog
	duckdb
	Boost::headers
)
tb_configure_flatbuffers(tbm-db-lib)

# Application executable
add_executable(
	tb-app
	# Entry Point
	"main.cpp"
	"app/application.cpp"
)

set_target_properties(tb-app PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

target_link_libraries(
	tb-app
	PRIVATE
 	tbm-core-lib
	tbm-db-lib
)