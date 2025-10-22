cmake_minimum_required(VERSION 3.20)
project(example-climate-control VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Find required packages
find_package(PkgConfig REQUIRED)
find_package(absl REQUIRED)
find_package(gRPC REQUIRED)
find_package(Protobuf REQUIRED)
find_package(glog REQUIRED)

# Try to find libvss-types first (shared dependency)
find_package(vss-types QUIET)
if(NOT vss-types_FOUND)
    # Check parent directory for development
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../libvss-types/CMakeLists.txt")
        message(STATUS "Found libvss-types in parent directory")
        add_subdirectory(../libvss-types ${CMAKE_BINARY_DIR}/libvss-types)
    else()
        message(STATUS "libvss-types not found, will be fetched by dependencies")
    endif()
endif()

# Find or add libkuksa-cpp
find_package(kuksa_cpp QUIET)
if(NOT kuksa_cpp_FOUND)
    # Check parent directory for development
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../libkuksa-cpp/CMakeLists.txt")
        message(STATUS "Using libkuksa-cpp from parent directory")
        set(BUILD_EXAMPLES OFF CACHE BOOL "Don't build kuksa-cpp examples" FORCE)
        set(BUILD_TESTS OFF CACHE BOOL "Don't build kuksa-cpp tests" FORCE)
        add_subdirectory(../libkuksa-cpp ${CMAKE_BINARY_DIR}/libkuksa-cpp)
    else()
        message(FATAL_ERROR "libkuksa-cpp not found. Please install it or place it in parent directory.")
    endif()
endif()

# Main executable
add_executable(example-climate-control
    src/main.cpp
    src/climate_control.cpp
)

target_link_libraries(example-climate-control
    PRIVATE
        kuksa::cpp
        glog::glog
        absl::status
        absl::statusor
)

# Install
install(TARGETS example-climate-control
    RUNTIME DESTINATION bin
)

# Copy VSS extensions file to build directory (for tests and runtime)
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/vss_extensions.json
    ${CMAKE_BINARY_DIR}/vss_extensions.json
    COPYONLY
)

# ============================================================================
# Tests
# ============================================================================
option(BUILD_TESTS "Build integration tests" ON)

if(BUILD_TESTS)
    find_package(GTest QUIET)
    if(GTest_FOUND)
        message(STATUS "Google Test found - building integration tests")
        enable_testing()
        add_subdirectory(tests)
    else()
        message(STATUS "Google Test not found - skipping tests")
    endif()
endif()
