project(byte_stream LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB BYTE_STREAM_SOURCES CONFIGURE_DEPENDS "source/*.cpp")

add_library(byte_stream SHARED ${BYTE_STREAM_SOURCES})

target_include_directories(byte_stream
PUBLIC
${CMAKE_CURRENT_SOURCE_DIR}/include
)

