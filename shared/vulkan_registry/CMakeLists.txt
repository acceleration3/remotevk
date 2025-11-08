project(remotevk-vulkan-registry LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(PUGIXML REQUIRED pugixml)
pkg_check_modules(SPDLOG REQUIRED spdlog)
pkg_check_modules(NLOHMANN_JSON REQUIRED nlohmann_json)

# Embed generator_settings.json into the library
set(GENERATOR_SETTINGS_JSON_PATH ${CMAKE_CURRENT_SOURCE_DIR}/generator_settings.json)
set(GENERATOR_SETTINGS_EMBEDDED_H ${CMAKE_CURRENT_BINARY_DIR}/generator_settings_embedded.h)

# Read the JSON file and embed it as a raw string literal
# No escaping needed for raw string literals - they handle everything
file(READ ${GENERATOR_SETTINGS_JSON_PATH} GENERATOR_SETTINGS_JSON_CONTENT)

# Generate the embedded header file
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/generator_settings_embedded.h.in
    ${GENERATOR_SETTINGS_EMBEDDED_H}
    @ONLY
)

# Mark as generated so CMake knows it will be created during build
set_source_files_properties(${GENERATOR_SETTINGS_EMBEDDED_H} PROPERTIES GENERATED TRUE)

file(GLOB VULKAN_REGISTRY_SOURCES CONFIGURE_DEPENDS "source/*.cpp")
add_library(vulkan_registry_static SHARED ${VULKAN_REGISTRY_SOURCES})
target_include_directories(vulkan_registry_static
PUBLIC
${CMAKE_CURRENT_SOURCE_DIR}/include
PRIVATE
${CMAKE_CURRENT_BINARY_DIR}
${PUGIXML_INCLUDE_DIRS}
${SPDLOG_INCLUDE_DIRS}
${NLOHMANN_JSON_INCLUDE_DIRS}
)
target_link_libraries(vulkan_registry_static
PRIVATE
${PUGIXML_LIBRARIES}
${SPDLOG_LIBRARIES}
${NLOHMANN_JSON_LIBRARIES}
)

# Make the library rebuild when generator_settings.json changes
# The configure_file above already handles the dependency, but we ensure it's explicit
add_custom_target(generator_settings_embedded ALL
    DEPENDS ${GENERATOR_SETTINGS_EMBEDDED_H}
)
add_dependencies(vulkan_registry_static generator_settings_embedded)

