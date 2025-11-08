project(remotevk-shared-generator)

find_package(spdlog REQUIRED)

add_executable(shared_source_generator source_generator.cpp)
target_include_directories(shared_source_generator
PRIVATE
${CMAKE_CURRENT_SOURCE_DIR}/../../vulkan_registry/include
)
target_link_libraries(shared_source_generator 
PRIVATE
vulkan_registry_static
spdlog::spdlog
)

set(VULKAN_REGISTRY_PATH "/usr/share/vulkan/registry/vk.xml")
set(GENERATOR_SETTINGS_JSON ${CMAKE_SOURCE_DIR}/shared/vulkan_registry/generator_settings.json)
set(GENERATED_HEADERS_PATH ${CMAKE_CURRENT_SOURCE_DIR}/../include)
set(GENERATED_SOURCES_PATH ${CMAKE_CURRENT_SOURCE_DIR}/../source)
set(GENERATED_SOURCES ${GENERATED_HEADERS_PATH}/messages.h ${GENERATED_HEADERS_PATH}/message_types.h ${GENERATED_SOURCES_PATH}/messages.cpp)

# Add command to run the generator
add_custom_command(
    OUTPUT ${GENERATED_SOURCES}
    COMMAND $<TARGET_FILE:shared_source_generator> ${VULKAN_REGISTRY_PATH} ${GENERATED_HEADERS_PATH} ${GENERATED_SOURCES_PATH} ${GENERATOR_SETTINGS_JSON}
    DEPENDS shared_source_generator ${GENERATOR_SETTINGS_JSON}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Running shared_source_generator to generate source files"
    VERBATIM
)

# Create a target that depends on the generated file
add_custom_target(shared_source_generator_generated ALL
    DEPENDS ${GENERATED_SOURCES}
)

