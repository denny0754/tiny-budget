include_guard(GLOBAL)

find_package(Flatbuffers CONFIG REQUIRED)

set(TB_FLATBUFFERS_DIR "${PROJECT_SOURCE_DIR}/resources/contracts")

function(tb_configure_flatbuffers TARGET_NAME)
	file(GLOB_RECURSE fbs_files CONFIGURE_DEPENDS "${TB_FLATBUFFERS_DIR}/*.fbs")
	if(NOT fbs_files)
		message(WARNING "No .fbs files found in ${TB_FLATBUFFERS_DIR}")
		return()
	endif()

	set(generated_include_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
	set(fbs_out_dir "${generated_include_dir}/tbi/contracts")
	file(MAKE_DIRECTORY "${fbs_out_dir}")

	set(generated_headers "")
	foreach(fbs_path IN LISTS fbs_files)
		get_filename_component(fbs_stem "${fbs_path}" NAME_WE)
		list(APPEND generated_headers "${fbs_out_dir}/${fbs_stem}_generated.h")
	endforeach()

	add_custom_command(
		OUTPUT ${generated_headers}
		COMMAND flatbuffers::flatc
			--cpp
			--cpp-std "c++17"
			-I "${TB_FLATBUFFERS_DIR}"
			-o "${fbs_out_dir}"
			${fbs_files}
		DEPENDS ${fbs_files}
		COMMENT "Generating FlatBuffers C++ headers from ${TB_FLATBUFFERS_DIR}..."
		VERBATIM
	)

	set(gen_target "generate_flatbuffers_${TARGET_NAME}")
	add_custom_target(${gen_target} DEPENDS ${generated_headers})

	add_dependencies(${TARGET_NAME} ${gen_target})
	target_include_directories(${TARGET_NAME} PUBLIC "${generated_include_dir}")
	target_link_libraries(${TARGET_NAME} PUBLIC flatbuffers::flatbuffers)

	# Expose .fbs files in Visual Studio Solution Explorer grouped by folder
	set_source_files_properties(${fbs_files} PROPERTIES HEADER_FILE_ONLY TRUE)
	target_sources(${TARGET_NAME} PRIVATE ${fbs_files})
	source_group(TREE "${TB_FLATBUFFERS_DIR}" PREFIX "Contracts" FILES ${fbs_files})
endfunction()
