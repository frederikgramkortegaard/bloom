cmake_minimum_required(VERSION 3.16)
project(bloom LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compiler warnings
add_compile_options(-Wall -Wpedantic)

# Fetch PEGTL
include(FetchContent)
FetchContent_Declare(
    pegtl
    GIT_REPOSITORY https://github.com/taocpp/PEGTL.git
    GIT_TAG main
)
FetchContent_MakeAvailable(pegtl)

# Find fmt
find_package(fmt REQUIRED)

# Collect all source files
file(GLOB SOURCES src/*.cpp)

# Create executable
add_executable(bloom ${SOURCES})

# Include directories
target_include_directories(bloom PRIVATE include)

# Link libraries
target_link_libraries(bloom PRIVATE pegtl fmt::fmt)

# Debug configuration
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(bloom PRIVATE DEBUG)
endif()

# Install target
install(TARGETS bloom DESTINATION bin)

# Testing
enable_testing()

file(GLOB_RECURSE TEST_FILES "${CMAKE_SOURCE_DIR}/tests/*.bloom")
foreach(TEST_FILE ${TEST_FILES})
    get_filename_component(TEST_NAME ${TEST_FILE} NAME_WE)
    get_filename_component(TEST_DIR ${TEST_FILE} DIRECTORY)
    get_filename_component(TEST_SUBDIR ${TEST_DIR} NAME)
    add_test(NAME ${TEST_SUBDIR}/${TEST_NAME} COMMAND $<TARGET_FILE:bloom> ${TEST_FILE})
endforeach()
