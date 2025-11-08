project(remotevk-icd)

find_package(Vulkan REQUIRED)
find_package(spdlog REQUIRED)

# Add generator subdirectory
add_subdirectory(generator)

# Mark generated sources as GENERATED so CMake doesn't require them to exist during configuration
set_source_files_properties(${GENERATED_SOURCES} PROPERTIES GENERATED TRUE)

# Collect all source files (excluding generated ones from source directory)
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "source/*.cpp" "include/*.h")

# Add library with both existing and generated sources
add_library(icd SHARED ${SOURCES} ${GENERATED_SOURCES})

target_include_directories(icd
PRIVATE
${CMAKE_CURRENT_SOURCE_DIR}/include
${VULKAN_INCLUDE_DIRS}
${GENERATED_SOURCE_DIR}
)
target_link_libraries(icd
PRIVATE 
${VULKAN_LIBRARIES} 
messages
transport
spdlog::spdlog
)

# Ensure generator executable and generated files are built before the library
add_dependencies(icd icd_source_generator icd_source_generator_generated)

# Create ICD manifest file after building the library
set(ICD_MANIFEST_PATH "${CMAKE_BINARY_DIR}/icd/remotevk_icd.json")

add_custom_command(TARGET icd POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/icd"
    COMMAND python3 -c
        "import json, pathlib; manifest_path = pathlib.Path('${ICD_MANIFEST_PATH}'); icd_lib = pathlib.Path('$<TARGET_FILE:icd>'); manifest = {'file_format_version': '1.0.0', 'ICD': {'library_path': str(icd_lib.resolve()), 'api_version': '1.4.0'}}; manifest_path.write_text(json.dumps(manifest, indent=4))"
    COMMENT "Creating ICD manifest file"
    VERBATIM
)