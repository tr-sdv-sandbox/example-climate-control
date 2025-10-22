/**
 * @file climate_control_integration_test.cpp
 * @brief Integration tests for Climate Protection System using YAML test definitions
 *
 * This test framework:
 * 1. Starts KUKSA databroker automatically with vss_extensions.json
 * 2. Starts the ClimateProtectionSystem application in-process
 * 3. Runs YAML test suites using the testing library TestRunner
 * 4. Everything is debuggable - set breakpoints in your application code!
 *
 * Usage:
 *   ./climate_control_integration_test
 *
 * Or with IDE debugger - just run the test and set breakpoints!
 */

#include <kuksa_cpp/testing/yaml_parser.hpp>
#include <kuksa_cpp/testing/kuksa_client_wrapper.hpp>
#include <kuksa_cpp/testing/test_runner.hpp>
#include <kuksa_cpp/testing/test_models.hpp>
#include <gtest/gtest.h>
#include <glog/logging.h>
#include "../src/climate_control.hpp"
#include <thread>
#include <memory>
#include <filesystem>
#include <sstream>

using namespace sdv::testing;

// ============================================================================
// KUKSA Test Fixture with Climate Protection VSS Config
// ============================================================================

class ClimateControlTestFixture : public ::testing::Test {
protected:
    static constexpr const char* KUKSA_IMAGE = "ghcr.io/eclipse-kuksa/kuksa-databroker:0.6.0";
    static constexpr const char* KUKSA_CONTAINER_NAME = "kuksa-climate-test-broker";
    static constexpr const char* FIXTURE_CONTAINER_NAME = "kuksa-climate-test-fixtures";
    static constexpr const char* KUKSA_PORT = "55557";  // Different port to avoid conflicts
    static std::string kuksa_address;
    static bool containers_started;

    static void SetUpTestSuite() {
        LOG(INFO) << "=== Setting up KUKSA test environment ===";

        // Check if KUKSA_ADDRESS environment variable is set
        const char* env_addr = std::getenv("KUKSA_ADDRESS");
        if (env_addr) {
            kuksa_address = env_addr;
            containers_started = true;
            LOG(INFO) << "Using KUKSA from environment: " << kuksa_address;
            LOG(WARNING) << "Fixture runner not started - assuming external setup";
            return;
        }

        // Check Docker availability
        if (std::system("docker --version > /dev/null 2>&1") != 0) {
            GTEST_SKIP() << "Docker is not available. Skipping integration tests.";
            return;
        }

        // Stop any existing test containers
        StopContainers();

        // Start KUKSA databroker container with our vss_extensions.json
        if (!StartKuksaDatabroker()) {
            GTEST_SKIP() << "Failed to start KUKSA databroker container. Skipping tests.";
            return;
        }

        kuksa_address = std::string("localhost:") + KUKSA_PORT;
        LOG(INFO) << "KUKSA databroker running at: " << kuksa_address;

        // Mark containers as started (fixture runner will be started per-test)
        containers_started = true;
    }

    static void TearDownTestSuite() {
        LOG(INFO) << "=== Tearing down KUKSA test environment ===";
        if (!std::getenv("KUKSA_ADDRESS")) {
            StopContainers();
        }
    }

    void SetUp() override {
        if (!containers_started) {
            GTEST_SKIP() << "Test containers not running";
        }
        LOG(INFO) << "Test: " << ::testing::UnitTest::GetInstance()->current_test_info()->name();
    }

    void TearDown() override {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    const std::string& getKuksaAddress() const {
        return kuksa_address;
    }

protected:
    bool StartFixtureRunnerForTest(const std::string& yaml_file) {
        LOG(INFO) << "Starting fixture runner for: " << yaml_file;

        std::filesystem::path test_dir = std::filesystem::current_path();
        std::filesystem::path yaml_path = test_dir / yaml_file;

        if (!std::filesystem::exists(yaml_path)) {
            LOG(ERROR) << "Test file not found: " << yaml_path;
            return false;
        }

        // Check if fixture runner image exists
        std::string check_image = "docker images kuksa-fixture-runner --format '{{.Repository}}' | grep -q kuksa-fixture-runner";
        if (std::system(check_image.c_str()) != 0) {
            LOG(WARNING) << "kuksa-fixture-runner image not found";
            LOG(WARNING) << "Build it from: https://github.com/tr-sdv-sandbox/kuksa-fixture-runner";
            return false;
        }

        std::stringstream cmd;
        cmd << "docker run -d --rm "
            << "--name " << FIXTURE_CONTAINER_NAME << " "
            << "--network host "
            << "-v " << test_dir.string() << ":/tests:ro "
            << "-e KUKSA_ADDRESS=localhost:" << KUKSA_PORT << " "
            << "kuksa-fixture-runner:latest "
            << "/tests/" << yaml_file;

        LOG(INFO) << "Docker command: " << cmd.str();

        if (std::system(cmd.str().c_str()) != 0) {
            LOG(ERROR) << "Failed to start fixture runner container";
            return false;
        }

        // Wait for fixture runner to start
        LOG(INFO) << "Waiting for fixture runner to initialize...";
        std::this_thread::sleep_for(std::chrono::seconds(2));

        // Check if container is still running
        if (std::system(("docker ps -q -f name=" + std::string(FIXTURE_CONTAINER_NAME) + " | grep -q .").c_str()) != 0) {
            LOG(ERROR) << "Fixture runner container stopped unexpectedly";
            [[maybe_unused]] int log_result = std::system(("docker logs " + std::string(FIXTURE_CONTAINER_NAME) + " 2>&1").c_str());
            return false;
        }

        LOG(INFO) << "Fixture runner ready!";
        return true;
    }

    void StopFixtureRunner() {
        LOG(INFO) << "=== Fixture Runner Logs ===";
        [[maybe_unused]] int log_result = std::system(("docker logs " + std::string(FIXTURE_CONTAINER_NAME) + " 2>&1").c_str());
        LOG(INFO) << "=== End Fixture Runner Logs ===";

        LOG(INFO) << "Stopping fixture runner...";
        [[maybe_unused]] int stop_result = std::system(("docker stop " + std::string(FIXTURE_CONTAINER_NAME) + " 2>/dev/null").c_str());
        [[maybe_unused]] int rm_result = std::system(("docker rm -f " + std::string(FIXTURE_CONTAINER_NAME) + " 2>/dev/null").c_str());
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

private:
    static bool StartKuksaDatabroker() {
        LOG(INFO) << "Starting KUKSA databroker container...";

        // Find the vss_extensions.json file
        // It should be in the parent directory of the build/tests directory
        std::string vss_path = "../vss_extensions.json";
        if (!std::filesystem::exists(vss_path)) {
            LOG(ERROR) << "vss_extensions.json not found at: " << std::filesystem::absolute(vss_path);
            LOG(ERROR) << "Make sure CMake copied it to the build directory";
            return false;
        }

        // Get absolute path for Docker mount
        std::filesystem::path abs_vss_path = std::filesystem::absolute(vss_path);
        LOG(INFO) << "Using VSS config: " << abs_vss_path;

        std::stringstream cmd;
        cmd << "docker run -d --rm "
            << "--name " << KUKSA_CONTAINER_NAME << " "
            << "-p " << KUKSA_PORT << ":55555 "
            << "-v " << abs_vss_path.string() << ":/vss/vss.json:ro "
            << KUKSA_IMAGE << " "
            << "--vss /vss/vss.json";

        LOG(INFO) << "Docker command: " << cmd.str();

        if (std::system(cmd.str().c_str()) != 0) {
            LOG(ERROR) << "Failed to start KUKSA databroker container";
            return false;
        }

        // Wait for container to be ready
        LOG(INFO) << "Waiting for KUKSA databroker to be ready...";
        for (int i = 0; i < 30; ++i) {
            std::this_thread::sleep_for(std::chrono::seconds(1));

            // Check if container is running
            if (std::system(("docker ps -q -f name=" + std::string(KUKSA_CONTAINER_NAME) + " | grep -q .").c_str()) != 0) {
                LOG(ERROR) << "Databroker container stopped unexpectedly";
                [[maybe_unused]] int log_result = std::system(("docker logs " + std::string(KUKSA_CONTAINER_NAME) + " 2>&1 | tail -20").c_str());
                return false;
            }

            // Check if port is open
            std::string check_cmd = "nc -z localhost " + std::string(KUKSA_PORT) + " 2>/dev/null";
            if (std::system(check_cmd.c_str()) == 0) {
                LOG(INFO) << "KUKSA databroker is ready!";
                return true;
            }
        }

        LOG(ERROR) << "Timeout waiting for KUKSA databroker to be ready";
        return false;
    }

    static bool StartFixtureRunner() {
        LOG(INFO) << "Starting kuksa-fixture-runner container...";

        // Get absolute path to test directory (contains YAML files)
        std::filesystem::path test_dir = std::filesystem::current_path();
        LOG(INFO) << "Test directory: " << test_dir;

        // Check if fixture runner image exists
        std::string check_image = "docker images kuksa-fixture-runner --format '{{.Repository}}' | grep -q kuksa-fixture-runner";
        if (std::system(check_image.c_str()) != 0) {
            LOG(WARNING) << "kuksa-fixture-runner image not found";
            LOG(WARNING) << "Build it from: https://github.com/tr-sdv-sandbox/kuksa-fixture-runner";
            return false;
        }

        std::stringstream cmd;
        cmd << "docker run -d --rm "
            << "--name " << FIXTURE_CONTAINER_NAME << " "
            << "--network host "  // Use host network to access KUKSA on localhost
            << "-v " << test_dir.string() << ":/tests:ro "
            << "-e KUKSA_ADDRESS=localhost:" << KUKSA_PORT << " "
            << "kuksa-fixture-runner:latest";

        LOG(INFO) << "Docker command: " << cmd.str();

        if (std::system(cmd.str().c_str()) != 0) {
            LOG(ERROR) << "Failed to start fixture runner container";
            return false;
        }

        // Wait a bit for fixture runner to start
        LOG(INFO) << "Waiting for fixture runner to start...";
        std::this_thread::sleep_for(std::chrono::seconds(2));

        // Check if container is still running
        if (std::system(("docker ps -q -f name=" + std::string(FIXTURE_CONTAINER_NAME) + " | grep -q .").c_str()) != 0) {
            LOG(ERROR) << "Fixture runner container stopped unexpectedly";
            [[maybe_unused]] int log_result = std::system(("docker logs " + std::string(FIXTURE_CONTAINER_NAME) + " 2>&1").c_str());
            return false;
        }

        LOG(INFO) << "Fixture runner is ready!";
        return true;
    }

    static void StopContainers() {
        LOG(INFO) << "Stopping test containers...";

        // Stop any fixture runner (in case it's still running)
        [[maybe_unused]] int stop_fixture = std::system(("docker stop " + std::string(FIXTURE_CONTAINER_NAME) + " 2>/dev/null").c_str());
        [[maybe_unused]] int rm_fixture = std::system(("docker rm -f " + std::string(FIXTURE_CONTAINER_NAME) + " 2>/dev/null").c_str());

        // Stop KUKSA databroker
        [[maybe_unused]] int stop_kuksa = std::system(("docker stop " + std::string(KUKSA_CONTAINER_NAME) + " 2>/dev/null").c_str());
        [[maybe_unused]] int rm_kuksa = std::system(("docker rm -f " + std::string(KUKSA_CONTAINER_NAME) + " 2>/dev/null").c_str());

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        containers_started = false;
    }

    static bool StartFixtureRunner() {
        // Deprecated - fixtures are now started per-test
        return true;
    }
};

// Static member definitions
std::string ClimateControlTestFixture::kuksa_address;
bool ClimateControlTestFixture::containers_started = false;

// ============================================================================
// Climate Control Integration Tests
// ============================================================================

class ClimateControlIntegrationTest : public ClimateControlTestFixture {
protected:
    std::unique_ptr<ClimateProtectionSystem> climate_system_;
    std::thread climate_thread_;

    void SetUp() override {
        ClimateControlTestFixture::SetUp();

        LOG(INFO) << "Starting ClimateProtectionSystem in-process...";

        // Create and start the climate protection system
        climate_system_ = std::make_unique<ClimateProtectionSystem>(getKuksaAddress());

        // Run in background thread
        climate_thread_ = std::thread([this]() {
            climate_system_->run();
        });

        // Give it time to connect and initialize
        std::this_thread::sleep_for(std::chrono::seconds(3));

        LOG(INFO) << "ClimateProtectionSystem started and ready";
    }

    void TearDown() override {
        LOG(INFO) << "Stopping ClimateProtectionSystem...";

        if (climate_system_) {
            climate_system_->stop();
        }

        if (climate_thread_.joinable()) {
            climate_thread_.join();
        }

        ClimateControlTestFixture::TearDown();
    }

    void RunYamlTestSuite(const std::string& yaml_file) {
        std::filesystem::path test_path = yaml_file;

        if (!std::filesystem::exists(test_path)) {
            FAIL() << "YAML test file not found: " << yaml_file;
        }

        LOG(INFO) << "Running YAML test suite: " << yaml_file;

        // Start fixture runner for this specific test
        if (!StartFixtureRunnerForTest(yaml_file)) {
            LOG(WARNING) << "Fixture runner failed to start - test may fail";
        }

        // Parse YAML file
        YamlParser parser;
        TestSuite suite = parser.parse_file(test_path.string());

        LOG(INFO) << "Test suite: " << suite.name;
        LOG(INFO) << "Test cases: " << suite.test_cases.size();

        // Create test client wrapper
        auto client = std::make_shared<KuksaClientWrapper>(getKuksaAddress());
        ASSERT_TRUE(client->connect()) << "Failed to connect test client to KUKSA";

        // Run the test suite
        TestRunner runner(client);
        TestSuiteResult result = runner.run_suite(suite);

        client->disconnect();

        // Report results
        LOG(INFO) << "=== Test Suite Results ===";
        LOG(INFO) << "Total: " << result.total;
        LOG(INFO) << "Passed: " << result.passed;
        LOG(INFO) << "Failed: " << result.failed;

        // Fail the GTest if any YAML tests failed
        EXPECT_EQ(result.failed, 0) << "YAML test suite had failures";
        EXPECT_GT(result.passed, 0) << "YAML test suite had no passing tests";

        // Stop fixture runner for this test
        StopFixtureRunner();
    }
};

// ============================================================================
// Test Cases - Run YAML Test Suites
// ============================================================================

TEST_F(ClimateControlIntegrationTest, SimpleBatteryTest) {
    RunYamlTestSuite("simple_battery_test.yaml");
}

TEST_F(ClimateControlIntegrationTest, SimpleFuelTest) {
    RunYamlTestSuite("simple_fuel_test.yaml");
}

TEST_F(ClimateControlIntegrationTest, HVACControlTest) {
    RunYamlTestSuite("hvac_control_test.yaml");
}

// ============================================================================
// Individual Unit Tests (Optional - for quick debugging)
// ============================================================================

TEST_F(ClimateControlIntegrationTest, QuickSmokeTest) {
    // Quick test to verify system is responsive
    auto client = std::make_shared<KuksaClientWrapper>(getKuksaAddress());
    ASSERT_TRUE(client->connect());

    // Inject good battery voltage
    EXPECT_TRUE(client->inject("Vehicle.LowVoltageBattery.CurrentVoltage", 24.5f));

    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    // Verify value was set
    auto voltage = client->get("Vehicle.LowVoltageBattery.CurrentVoltage");
    ASSERT_TRUE(voltage.has_value());

    client->disconnect();

    LOG(INFO) << "Smoke test passed - system is responsive";
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    google::InitGoogleLogging(argv[0]);
    FLAGS_logtostderr = 1;
    FLAGS_minloglevel = google::GLOG_INFO;

    LOG(INFO) << "===================================================================";
    LOG(INFO) << "Climate Protection System Integration Tests";
    LOG(INFO) << "===================================================================";
    LOG(INFO) << "";
    LOG(INFO) << "This test suite:";
    LOG(INFO) << "  1. Automatically starts KUKSA databroker in Docker";
    LOG(INFO) << "  2. Uses vss_extensions.json from the build directory";
    LOG(INFO) << "  3. Starts ClimateProtectionSystem in-process (debuggable!)";
    LOG(INFO) << "  4. Runs YAML test suites using the testing framework";
    LOG(INFO) << "";
    LOG(INFO) << "Set breakpoints in your application code and debug away!";
    LOG(INFO) << "===================================================================";
    LOG(INFO) << "";

    return RUN_ALL_TESTS();
}
