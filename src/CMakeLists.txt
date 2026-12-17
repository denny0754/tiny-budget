find_package(fmt CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(wt CONFIG REQUIRED)
find_package(Boost REQUIRED)
find_package(unofficial-sodium CONFIG REQUIRED)

find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

include("${PROJECT_SOURCE_DIR}/cmake/DatabaseMigration.cmake")

# Headless core library
add_library(tb-core-lib STATIC
	"core/db/DatabaseWorker.cpp"
	"core/db/GenericSession.cpp"
	"core/db/SecuritySession.cpp"
	"core/db/UserSession.cpp"
	"core/db/repo/AccountRepository.cpp"
	"core/db/repo/AccountTypeRepository.cpp"
	"core/db/repo/AuthRepository.cpp"
	"core/db/repo/BookRepository.cpp"
	"core/db/repo/CurrencyRepository.cpp"
	"core/db/repo/PartnerRepository.cpp"
	"core/db/repo/ProductRepository.cpp"
	"core/db/repo/TransactionRepository.cpp"
	"core/db/repo/TransactionItemRepository.cpp"

	"core/models/dbo/migrations/User.cpp"
	"core/models/dbo/migrations/Security.cpp"
	"core/app/Application.cpp"

	"ui/stores/SystemStore.cpp"
	"ui/stores/UserStore.cpp"
	"ui/stores/AuthStore.cpp"
	"ui/stores/AccountStore.cpp"
	"ui/stores/AccountTypeStore.cpp"
	"ui/stores/BookStore.cpp"
	"ui/stores/CurrencyStore.cpp"
	"ui/stores/PartnerStore.cpp"
	"ui/stores/ProductStore.cpp"
	"ui/stores/TransactionStore.cpp"
	"ui/ViewManager.cpp"
	"ui/views/AuthForm.cpp"
	"ui/views/SideMenu.cpp"
	"ui/views/AccountsView.cpp"
	"ui/views/BooksView.cpp"
	"ui/views/PartnersView.cpp"
	"ui/views/ProductsView.cpp"
	"ui/views/TransactionsView.cpp"
	"ui/views/SettingsView.cpp"
	"ui/styles/ThemeManager.cpp"

	"events/Dispatcher.cpp"

	"utils/i18n.cpp"
	"utils/Logger.cpp"
)

tb_configure_migration_seeds(tb-core-lib)

target_include_directories(tb-core-lib PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(tb-core-lib PUBLIC cxx_std_20)
target_compile_definitions(tb-core-lib PUBLIC
	$<$<CONFIG:Debug>:TRX_DEVELOPER_BUILD>
)

target_link_libraries(
	tb-core-lib
	PUBLIC
	glfw
	OpenGL::GL
	imgui::imgui
	fmt::fmt
	spdlog::spdlog
	nlohmann_json::nlohmann_json
	Wt::Wt
	Wt::Dbo
	Wt::DboSqlite3
	Boost::headers
	unofficial-sodium::sodium
)

if(UNIX AND NOT APPLE)
	find_package(PkgConfig REQUIRED)
	pkg_check_modules(WT_STATIC_DEPS REQUIRED pangoft2 fontconfig freetype2 gio-2.0)
	target_link_libraries(tb-core-lib PUBLIC ${WT_STATIC_DEPS_STATIC_LDFLAGS})
endif()

#
# On Windows, /SUBSYSTEM defaults to CONSOLE.
# For release version, we need to link the application using
# /SUBSYSTEM:WINDOWS.
# On "Debug" build, we still leave console for logging.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
	if(WIN32)
		set(CMAKE_WIN32_EXECUTABLE ON)
	endif()
endif()

# Application executable
add_executable(
	tb-app
	# Entry Point
	"main.cpp"
)

set_target_properties(tb-app PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

target_link_libraries(
	tb-app
	PRIVATE
	tb-core-lib
)

# Copy locales directory next to the compiled executable
add_custom_command(
	TARGET tb-app POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
		"${PROJECT_SOURCE_DIR}/resources/locales"
		"$<TARGET_FILE_DIR:tb-app>/locales"
	COMMENT "Copying locales directory to $<TARGET_FILE_DIR:tb-app>/locales"
)

add_custom_command(
	TARGET tb-app POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
		"${PROJECT_SOURCE_DIR}/resources/themes"
		"$<TARGET_FILE_DIR:tb-app>/themes"
	COMMENT "Copying themes directory to $<TARGET_FILE_DIR:tb-app>/themes"
)