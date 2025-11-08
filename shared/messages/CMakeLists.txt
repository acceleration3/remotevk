project(remotevk-messages LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(spdlog REQUIRED)

# Add generator subdirectory
add_subdirectory(generator)

# Create messages library
file(GLOB MESSAGES_SOURCES CONFIGURE_DEPENDS "source/*.cpp")
add_library(messages SHARED ${MESSAGES_SOURCES})

target_include_directories(messages
PUBLIC
${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(messages
PRIVATE
byte_stream
vulkan_registry_static
spdlog::spdlog
)

# Ensure generator executable and generated files are built before the library
add_dependencies(messages shared_source_generator shared_source_generator_generated)

