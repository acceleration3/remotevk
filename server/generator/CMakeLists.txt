project(remotevk-server-generator)

find_package(spdlog REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PUGIXML REQUIRED pugixml)

add_executable(server_source_generator source_generator.cpp)
target_include_directories(server_source_generator
PRIVATE
${CMAKE_SOURCE_DIR}/shared/vulkan_registry/include
${PUGIXML_INCLUDE_DIRS}
)
target_link_libraries(server_source_generator 
PRIVATE
vulkan_registry_static
${PUGIXML_LIBRARIES}
spdlog::spdlog
)

set(VULKAN_REGISTRY_PATH "/usr/share/vulkan/registry/vk.xml")
set(GENERATOR_SETTINGS_JSON ${CMAKE_SOURCE_DIR}/shared/vulkan_registry/generator_settings.json)
set(GENERATED_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../source/generated_server.cpp)
set(GENERATED_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../source)

# Add command to run the generator
add_custom_command(
    OUTPUT ${GENERATED_SOURCES}
    COMMAND $<TARGET_FILE:server_source_generator> ${VULKAN_REGISTRY_PATH} ${GENERATED_SOURCES} ${GENERATOR_SETTINGS_JSON}
    DEPENDS server_source_generator ${GENERATOR_SETTINGS_JSON}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Running server_source_generator to generate source files"
    VERBATIM
)

# Create a target that depends on the generated file
add_custom_target(server_source_generator_generated ALL
    DEPENDS ${GENERATED_SOURCES}
)

