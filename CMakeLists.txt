cmake_minimum_required(VERSION 3.22)
project(HBNM LANGUAGES CXX)

# Export compile_commands.json for LSP/clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Drogon REQUIRED)

add_executable(hbnm
    src/main.cpp
    src/controller/root_controller.cpp
    src/controller/sqlite_api_controller.cpp
    src/controller/log_view_controller.cpp
    src/db/initialize.cpp
    src/db/access_log.cpp
  src/filters/allowed_origins.cpp
  src/filters/api_key_validator.cpp
  src/filters/ip_control.cpp
  src/filters/rate_limiter.cpp
  src/filters/security_middleware.cpp
  src/utils/json_response.cpp
)

target_link_libraries(hbnm 
  PRIVATE Drogon::Drogon
  PRIVATE sqlite3
)

target_include_directories(hbnm
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Copy config files into build directory
add_custom_target(copy_config ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/config
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${CMAKE_SOURCE_DIR}/config/server.json
          ${CMAKE_BINARY_DIR}/config/server.json
  COMMENT "Copy config/server.json to build dir")

# Install rules
include(GNUInstallDirs)
install(TARGETS hbnm RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES config/server.json DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/hbnm RENAME server.json)
install(FILES public/error/404.html public/error/502.html DESTINATION ${CMAKE_INSTALL_DATADIR}/hbnm/public/error)

# Tests
include(CTest)
if (BUILD_TESTING)
  add_executable(hbnm_tests
    tests/allowed_origins_test.cpp
    src/filters/allowed_origins.cpp
  )
  target_include_directories(hbnm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  add_test(NAME allowed_origins_test COMMAND hbnm_tests)
endif()

# Create/refresh a top-level compile_commands.json symlink (or copy on Windows)
if (WIN32)
  add_custom_target(link_compile_commands ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_BINARY_DIR}/compile_commands.json
            ${CMAKE_SOURCE_DIR}/compile_commands.json
    COMMENT "Copy compile_commands.json to project root for clangd")
else()
  add_custom_target(link_compile_commands ALL
    COMMAND ${CMAKE_COMMAND} -E rm -f ${CMAKE_SOURCE_DIR}/compile_commands.json
    COMMAND ${CMAKE_COMMAND} -E create_symlink
            ${CMAKE_BINARY_DIR}/compile_commands.json
            ${CMAKE_SOURCE_DIR}/compile_commands.json
    COMMENT "Symlink compile_commands.json to project root for clangd")
endif()
