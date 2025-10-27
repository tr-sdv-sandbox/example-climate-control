/**
 * @file climate_control_yaml_fixture_test.cpp
 * @brief Simplified integration tests using YamlTestFixture from libkuksa-cpp
 *
 * This demonstrates the simplified approach using the library's built-in
 * YamlTestFixture instead of custom container management.
 *
 * Compare with climate_control_integration_test.cpp to see the difference:
 * - Old: ~442 lines of custom infrastructure
 * - New: ~60 lines using YamlTestFixture
 */

#include <kuksa_cpp/testing/gtest_integration.hpp>
#include "../src/climate_control.hpp"
#include <thread>

using namespace sdv::testing;

class ClimateControlYamlFixtureTest : public YamlTestFixture {
protected:
    /**
     * Provide custom VSS schema with climate control signals
     */
    std::string GetVssSchema() const override {
        return "../vss_climate_control.json";
    }

    /**
     * Use custom port to avoid conflicts with other tests
     */
    uint16_t GetKuksaPort() const override {
        return 55557;
    }

    /**
     * Start climate protection system in-process
     */
    void StartTestSubject() override {
        std::string kuksa_url = "localhost:" + std::to_string(GetActualKuksaPort());
        LOG(INFO) << "Starting ClimateProtectionSystem, connecting to: " << kuksa_url;

        climate_system_ = std::make_unique<ClimateProtectionSystem>(kuksa_url);

        // Run in background thread (allows debugging with breakpoints!)
        climate_thread_ = std::thread([this]() {
            climate_system_->run();
        });

        // Give system time to connect and initialize
        std::this_thread::sleep_for(std::chrono::seconds(3));

        LOG(INFO) << "ClimateProtectionSystem started and ready for testing";
    }

    /**
     * Stop climate protection system cleanly
     */
    void StopTestSubject() override {
        LOG(INFO) << "Stopping ClimateProtectionSystem...";

        if (climate_system_) {
            climate_system_->stop();
        }

        if (climate_thread_.joinable()) {
            climate_thread_.join();
        }

        LOG(INFO) << "ClimateProtectionSystem stopped";
    }

private:
    std::unique_ptr<ClimateProtectionSystem> climate_system_;
    std::thread climate_thread_;
};

// ============================================================================
// Test Cases - Run YAML Test Suites
// ============================================================================

TEST_F(ClimateControlYamlFixtureTest, SimpleBatteryTest) {
    RunYamlTestSuite("simple_battery_test.yaml");
}

TEST_F(ClimateControlYamlFixtureTest, SimpleFuelTest) {
    RunYamlTestSuite("simple_fuel_test.yaml");
}

TEST_F(ClimateControlYamlFixtureTest, HVACControlTest) {
    RunYamlTestSuite("hvac_control_test.yaml");
}

TEST_F(ClimateControlYamlFixtureTest, QuickSmokeTest) {
    // Quick test to verify system is responsive
    auto client = GetKuksaClient();

    // Inject good battery voltage
    EXPECT_TRUE(client->inject("Vehicle.LowVoltageBattery.CurrentVoltage", 24.5f));

    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    // Verify value was set
    auto voltage = client->get("Vehicle.LowVoltageBattery.CurrentVoltage");
    ASSERT_TRUE(voltage.has_value());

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
    LOG(INFO) << "Climate Protection System Integration Tests (YamlTestFixture)";
    LOG(INFO) << "===================================================================";
    LOG(INFO) << "";
    LOG(INFO) << "This test suite demonstrates the simplified YamlTestFixture approach:";
    LOG(INFO) << "  1. Automatic KUKSA databroker startup with custom VSS schema";
    LOG(INFO) << "  2. ClimateProtectionSystem runs in-process (debuggable!)";
    LOG(INFO) << "  3. Automatic fixture runner management (from YAML)";
    LOG(INFO) << "  4. Clean container cleanup on exit";
    LOG(INFO) << "";
    LOG(INFO) << "Set breakpoints in climate_control.cpp and debug away!";
    LOG(INFO) << "===================================================================";
    LOG(INFO) << "";

    return RUN_ALL_TESTS();
}
