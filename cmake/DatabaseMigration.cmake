include_guard(GLOBAL)

set(TB_MIGRATIONS_DIR "${PROJECT_SOURCE_DIR}/resources/migrations")

# Register migration versions here (add "v1.1", "v2.0", etc. as new versions are created)
set(TB_MIGRATION_VERSIONS "v1.0")

set(TB_MIGRATION_FILES_v1.0
	"${TB_MIGRATIONS_DIR}/v1.0/languages.json"
	"${TB_MIGRATIONS_DIR}/v1.0/account_types.json"
	"${TB_MIGRATIONS_DIR}/v1.0/book_statuses.json"
	"${TB_MIGRATIONS_DIR}/v1.0/currencies.json"
)

function(tb_configure_migration_seeds TARGET_NAME)
	set(all_migration_files "")
	set(TB_GENERATED_SEED_NAMESPACES "")

	foreach(ver IN LISTS TB_MIGRATION_VERSIONS)
		string(REPLACE "." "_" ver_ns "${ver}")
		string(APPEND TB_GENERATED_SEED_NAMESPACES "namespace ${ver_ns}\n{\n\n")

		foreach(json_path IN LISTS TB_MIGRATION_FILES_${ver})
			list(APPEND all_migration_files "${json_path}")

			get_filename_component(file_stem "${json_path}" NAME_WE)
			string(TOUPPER "${file_stem}" const_name)

			file(READ "${json_path}" json_content)

			string(APPEND TB_GENERATED_SEED_NAMESPACES
				"inline constexpr std::string_view k${const_name} = R\"TB_JSON(${json_content})TB_JSON\";\n\n"
			)
		endforeach()

		string(APPEND TB_GENERATED_SEED_NAMESPACES "} // ns ${ver_ns}\n\n")
	endforeach()

	# Re-run CMake configure automatically whenever any JSON seed file is modified
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${all_migration_files})

	set(generated_include_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
	configure_file(
		"${TB_MIGRATIONS_DIR}/MigrationSeeds.hpp.in"
		"${generated_include_dir}/tb/generated/MigrationSeeds.hpp"
		@ONLY
	)

	target_include_directories(${TARGET_NAME} PRIVATE "${generated_include_dir}")

	# Expose JSON files in Visual Studio Solution Explorer grouped by version folder
	set_source_files_properties(${all_migration_files} PROPERTIES HEADER_FILE_ONLY TRUE)
	target_sources(${TARGET_NAME} PRIVATE ${all_migration_files})
	source_group(TREE "${TB_MIGRATIONS_DIR}" PREFIX "Migration Seeds" FILES ${all_migration_files})

	if(MSVC)
		target_compile_options(${TARGET_NAME} PUBLIC /utf-8)
	endif()
endfunction()