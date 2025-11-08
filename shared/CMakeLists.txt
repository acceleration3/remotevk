project(shared LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build byte_stream library first (needed by messages)
add_subdirectory(byte_stream)

# Build vulkan_registry library (needed by messages)
add_subdirectory(vulkan_registry)

# Build messages library (depends on vulkan_registry and byte_stream)
add_subdirectory(messages)

# Build transport library
add_subdirectory(transport)
