cmake_minimum_required(VERSION 3.16)
project(bloom LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compiler warnings
add_compile_options(-Wall -Wpedantic)

# Find MLIR/LLVM
find_package(MLIR REQUIRED CONFIG)
find_package(LLVM REQUIRED CONFIG)

message(STATUS "Using MLIRConfig.cmake in: ${MLIR_DIR}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

list(APPEND CMAKE_MODULE_PATH "${MLIR_CMAKE_DIR}")
list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")

include(TableGen)
include(AddLLVM)
include(AddMLIR)

include_directories(${LLVM_INCLUDE_DIRS})
include_directories(${MLIR_INCLUDE_DIRS})
include_directories(${PROJECT_SOURCE_DIR}/include)
include_directories(${PROJECT_BINARY_DIR}/include)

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
file(GLOB SOURCES src/*.cpp lib/Bloom/*.cpp)

# Create executable
add_executable(bloom ${SOURCES})

# Include directories
target_include_directories(bloom PRIVATE include)

# Add dialect library
add_subdirectory(include/Bloom/IR)
add_subdirectory(lib/Bloom)

# Link libraries
target_link_libraries(bloom PRIVATE
  pegtl
  fmt::fmt
  BloomIR
  MLIRIR
  MLIRFuncDialect
  MLIRArithDialect
  MLIRMathDialect
  MLIRTensorDialect
  MLIRSCFDialect
  MLIRLinalgDialect
  MLIRSupport
)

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
