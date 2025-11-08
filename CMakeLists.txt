cmake_minimum_required(VERSION 3.20)
project(remote-vk LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(shared)
add_subdirectory(icd)
add_subdirectory(server)