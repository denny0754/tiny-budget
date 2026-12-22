if(UNIX AND NOT APPLE)
	find_package(PkgConfig REQUIRED)
	pkg_check_modules(WT_STATIC_DEPS REQUIRED pangoft2 fontconfig freetype2 gio-2.0)
	target_link_libraries(tb-core-lib PUBLIC ${WT_STATIC_DEPS_STATIC_LDFLAGS})
endif()

# On Windows, /SUBSYSTEM defaults to CONSOLE.
# For release version, we need to link the application using
# /SUBSYSTEM:WINDOWS.
# On "Debug" build, we still leave console for logging.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
	if(WIN32)
		set(CMAKE_WIN32_EXECUTABLE ON)
	endif()
endif()