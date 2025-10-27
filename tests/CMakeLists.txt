# Integration tests for Climate Protection System

# Find Google Test
find_package(GTest REQUIRED)

# Find the testing library from libkuksa-cpp
set(LIBKUKSA_BUILD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../libkuksa-cpp/build")
if(EXISTS "${LIBKUKSA_BUILD_DIR}/libsdv_testing.a")
    message(STATUS "Found sdv_testing library at: ${LIBKUKSA_BUILD_DIR}/libsdv_testing.a")
    set(SDV_TESTING_LIBRARY "${LIBKUKSA_BUILD_DIR}/libsdv_testing.a")
    set(SDV_TESTING_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../libkuksa-cpp/include")
else()
    message(WARNING "sdv_testing library not found. Build libkuksa-cpp first with WITH_TESTING=ON")
endif()

# Create integration test executable
add_executable(climate_control_integration_test
    climate_control_integration_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/climate_control.cpp
)

# Include directories
target_include_directories(climate_control_integration_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${SDV_TESTING_INCLUDE_DIR}
)

# Link libraries
target_link_libraries(climate_control_integration_test
    PRIVATE
        ${SDV_TESTING_LIBRARY}
        kuksa::cpp
        GTest::gtest
        GTest::gtest_main
        glog::glog
        absl::status
        absl::statusor
        yaml-cpp
)

# Copy YAML test files to build directory
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/simple_battery_test.yaml
    ${CMAKE_BINARY_DIR}/tests/simple_battery_test.yaml
    COPYONLY
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/simple_fuel_test.yaml
    ${CMAKE_BINARY_DIR}/tests/simple_fuel_test.yaml
    COPYONLY
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/hvac_control_test.yaml
    ${CMAKE_BINARY_DIR}/tests/hvac_control_test.yaml
    COPYONLY
)

# ============================================================================
# New YamlTestFixture-based test (simplified)
# ============================================================================

add_executable(climate_control_yaml_fixture_test
    climate_control_yaml_fixture_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/climate_control.cpp
)

target_include_directories(climate_control_yaml_fixture_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${SDV_TESTING_INCLUDE_DIR}
)

target_link_libraries(climate_control_yaml_fixture_test
    PRIVATE
        ${SDV_TESTING_LIBRARY}
        kuksa::cpp
        GTest::gtest
        glog::glog
        absl::status
        absl::statusor
        yaml-cpp
)

# Copy VSS schema to build directory
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/../vss_climate_control.json
    ${CMAKE_BINARY_DIR}/vss_climate_control.json
    COPYONLY
)

# Add test to CTest
add_test(
    NAME ClimateControlYamlFixtureTests
    COMMAND climate_control_yaml_fixture_test
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

# VSS extensions file is already copied by parent CMakeLists.txt to ${CMAKE_BINARY_DIR}/vss_extensions.json

# Add original test to CTest
add_test(
    NAME ClimateControlIntegrationTests
    COMMAND climate_control_integration_test
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)
