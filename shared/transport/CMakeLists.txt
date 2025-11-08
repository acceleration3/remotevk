cmake_minimum_required(VERSION 3.20)
project(remotevk-transport LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(spdlog REQUIRED)

file(GLOB TRANSPORT_SOURCES CONFIGURE_DEPENDS "source/*.cpp")
add_library(transport SHARED ${TRANSPORT_SOURCES})

target_include_directories(transport
PUBLIC
${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(transport
PRIVATE
spdlog::spdlog
)