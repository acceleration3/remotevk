project(remotevk-server)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(spdlog REQUIRED)

# Add generator subdirectory
add_subdirectory(generator)

# Mark generated sources as GENERATED so CMake doesn't require them to exist during configuration
set_source_files_properties(${GENERATED_SOURCES} PROPERTIES GENERATED TRUE)

# Collect all source files (excluding generated ones from source directory)
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "source/*.cpp" "include/*.h")

# Add executable with both existing and generated sources
add_executable(server ${SOURCES} ${GENERATED_SOURCES})

target_include_directories(server
PRIVATE
${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(server
PRIVATE 
messages
transport
byte_stream
spdlog::spdlog
)

# Ensure generator executable and generated files are built before the executable
add_dependencies(server server_source_generator server_source_generator_generated)

