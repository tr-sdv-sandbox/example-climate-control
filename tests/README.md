# Climate Protection System Tests

This directory contains tests for the Climate Protection System, which monitors and protects the vehicle from battery/fuel exhaustion during climate control operation.

## Test Structure

### YAML Test Suites (for kuksa-fixture-runner)

The YAML tests are designed to run with the [kuksa-fixture-runner](https://github.com/tr-sdv-sandbox/kuksa-fixture-runner) framework. They provide declarative, scenario-based testing.

#### Test Files

1. **battery_protection.yaml** - Battery monitoring and protection scenarios
   - Normal monitoring with healthy battery
   - Battery critical → engine start for charging
   - Battery recovery → engine stop after minimum runtime
   - Signal quality handling (STALE, NOT_AVAILABLE)

2. **fuel_protection.yaml** - Fuel monitoring and protection scenarios
   - Normal monitoring with adequate fuel
   - Fuel critical → HVAC shutdown
   - Fuel recovery → return to monitoring
   - Fuel critical during engine charging → stop engine
   - Signal quality handling

3. **emergency_scenarios.yaml** - Complex emergency conditions
   - Both battery AND fuel critical → emergency shutdown
   - Battery critical with insufficient fuel
   - Signal loss during engine charging → safe mode
   - Multiple signal quality issues

4. **end_to_end.yaml** - Complete workflow scenarios
   - Car parked overnight with HVAC on
   - Low fuel warning during remote climate
   - Battery drains while fuel is low (double trouble)
   - Hot day with multiple charge cycles

### Running YAML Tests

Using kuksa-fixture-runner container:

```bash
# Run all test suites
docker run --rm \
  -v $(pwd)/tests:/tests \
  -v $(pwd)/vss_extensions.json:/app/vss_extensions.json \
  kuksa-fixture-runner:latest \
  /tests/battery_protection.yaml

# Run specific test suite
docker run --rm \
  -v $(pwd)/tests:/tests \
  kuksa-fixture-runner:latest \
  /tests/end_to_end.yaml
```

## Application Under Test

### Climate Protection System

The system monitors VSS signals and protects the vehicle from battery/fuel exhaustion:

**State Machines:**

1. **ClimateProtectionStateMachine** - Main protection logic
   - `MONITORING` - Normal monitoring, no intervention
   - `BATTERY_LOW_ENGINE_START` - Battery critical, starting engine
   - `ENGINE_CHARGING` - Engine running for battery charging
   - `FUEL_LOW_HVAC_SHUTDOWN` - Fuel critical, HVAC shut down
   - `EMERGENCY_SHUTDOWN` - Both battery and fuel critical

2. **EngineManagementStateMachine** - Engine control
   - `STOPPED` - Engine not running
   - `STARTING` - Engine start command sent
   - `RUNNING_FOR_CHARGE` - Engine running for battery charging
   - `STOPPING` - Engine stop command sent

**Monitored Signals:**

- `Vehicle.LowVoltageBattery.CurrentVoltage` (critical)
- `Vehicle.OBD.FuelLevel` (critical)
- `Vehicle.Cabin.HVAC.IsAirConditioningActive` (read + write)
- `Vehicle.Powertrain.CombustionEngine.IsRunning`
- `Vehicle.OBD.CoolantTemperature`
- `Vehicle.Cabin.HVAC.AmbientAirTemperature`
- `Vehicle.Cabin.HVAC.Station.Row1.Driver.Temperature`

**Custom Signals (vss_extensions.json):**

- `Vehicle.Private.Engine.IsStartWithoutIntentionToDrive` - Engine start actuator
- `Vehicle.Private.HVAC.MinimumBatteryVoltageForHVAC` - Config (default: 23.6V)
- `Vehicle.Private.HVAC.MinimumFuelLevelForHVAC` - Config (default: 10.0%)

**Protection Thresholds:**

- Battery critical: < 23.6V (configurable)
- Battery safe/recovered: > 24.8V
- Fuel critical: < 10% (configurable)
- Fuel recovered: > 15% (threshold + 5% hysteresis)
- Engine minimum runtime: 10 minutes

## GTest Integration Tests

The GTest integration tests (`climate_control_integration_test.cpp`) provide a fully debuggable test environment:

### How It Works

1. **KuksaTestFixture** automatically starts:
   - KUKSA databroker in Docker using `vss_extensions.json`
   - kuksa-fixture-runner in Docker for hardware simulation
2. **ClimateProtectionSystem** runs in-process in a background thread (fully debuggable!)
3. **Fixture runner** simulates hardware responses (engine actuator, etc.)
4. **TestRunner** executes YAML test suites from the testing library
5. **Everything coordinated** - your app is debuggable, fixtures run in Docker

### Prerequisites

The integration tests require:
1. **Docker** - for KUKSA databroker and fixture runner
2. **kuksa-fixture-runner** Docker image - for hardware simulation

Build the fixture runner image:
```bash
git clone https://github.com/tr-sdv-sandbox/kuksa-fixture-runner
cd kuksa-fixture-runner
docker build -t kuksa-fixture-runner:latest .
```

### Running the Tests

```bash
# Build the tests
cd build
cmake .. -DBUILD_TESTS=ON
make climate_control_integration_test

# Run all tests (automatically starts Docker containers)
cd tests
./climate_control_integration_test

# Run specific test
./climate_control_integration_test --gtest_filter=ClimateControlIntegrationTest.BatteryProtectionTests
```

The test automatically:
1. Starts KUKSA databroker with `vss_extensions.json`
2. Starts kuksa-fixture-runner for hardware simulation
3. Runs your ClimateProtectionSystem in-process
4. Executes YAML test suites
5. Cleans up containers on exit

### Debugging in IDE

The test framework is designed for debugging:

1. Open the test in your IDE (CLion, VSCode, etc.)
2. Set breakpoints in your application code (`src/climate_control.cpp`)
3. Run the test in debug mode
4. Breakpoints will hit when the YAML tests trigger your code!

Example: Set a breakpoint in `ClimateProtectionSystem::handle_battery_voltage_change()`, then run `BatteryProtectionTests`. When the YAML test injects a battery voltage change, your breakpoint will hit.

### Test Structure

- `QuickSmokeTest` - Fast connectivity check
- `BatteryProtectionTests` - Runs `battery_protection.yaml`
- `FuelProtectionTests` - Runs `fuel_protection.yaml`
- `EmergencyScenarios` - Runs `emergency_scenarios.yaml`
- `EndToEndScenarios` - Runs `end_to_end.yaml`

### Environment Variables

- `KUKSA_ADDRESS` - Use existing KUKSA instance (e.g., `localhost:55555`)
  - If not set, test will start its own Docker containers
  - **Note:** When using external KUKSA, you must also run fixture runner separately

Example:
```bash
# Use existing KUKSA + fixture runner
export KUKSA_ADDRESS=localhost:55555

# Start fixture runner separately (in another terminal)
docker run --rm --network host \
  -v $(pwd):/tests \
  -e KUKSA_ADDRESS=localhost:55555 \
  kuksa-fixture-runner:latest

# Run tests
./climate_control_integration_test
```

### Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│  GTest Process (Debuggable!)                                    │
│  ┌──────────────────────────────────────────────────────────┐  │
│  │  ClimateProtectionSystem (your app in background thread) │  │
│  │  - Connects to KUKSA                                      │  │
│  │  - Subscribes to battery/fuel signals                     │  │
│  │  - Controls HVAC and engine                               │  │
│  │  - SET BREAKPOINTS HERE!                                  │  │
│  └──────────────────────────────────────────────────────────┘  │
│  ┌──────────────────────────────────────────────────────────┐  │
│  │  TestRunner (executes YAML tests)                         │  │
│  │  - Injects signals via KUKSA                              │  │
│  │  - Verifies state transitions                             │  │
│  │  - Checks expected values                                 │  │
│  └──────────────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────────────┘
                              ↕ gRPC
┌─────────────────────────────────────────────────────────────────┐
│  Docker: KUKSA Databroker                                        │
│  - VSS signal database                                           │
│  - Routes actuations to providers                                │
│  - Publishes sensor updates                                      │
└─────────────────────────────────────────────────────────────────┘
                              ↕ gRPC
┌─────────────────────────────────────────────────────────────────┐
│  Docker: kuksa-fixture-runner                                    │
│  - Simulates engine responding to start/stop commands            │
│  - Acts as actuator provider                                     │
│  - Mirrors TARGET → ACTUAL (with delay)                          │
└─────────────────────────────────────────────────────────────────┘
```

## Old Test Files

Files with `.old` extension are from a previous version of the application and are kept for reference only:
- `simple_ac_test.yaml.old`
- `verification_example.yaml.old`
- `integration.yaml.old`
- `functional_test_v1.yaml.old`

These files test a different application (RemoteClimateControl) and should not be used.

## Test Development Guide

### Writing New YAML Tests

1. **Define fixtures** - Simulate hardware responses (e.g., engine actuator mirror)
2. **Setup initial state** - Set signal values before test starts
3. **Execute test steps** - Inject signal changes, wait for processing
4. **Verify state transitions** - Check state machine transitions occurred
5. **Verify signal outputs** - Check actuator commands were sent

### Example Test Case Structure

```yaml
test_cases:
  - name: "Descriptive Test Name"
    description: "What this test verifies"
    requirements: ["REQ-ID-001"]
    steps:
      # Inject input signal
      - inject:
          path: "Vehicle.LowVoltageBattery.CurrentVoltage"
          value: 23.0

      # Wait for processing
      - wait: 1.5

      # Verify state transition
      - expect_transition:
          machine: "ClimateProtectionStateMachine"
          from: "MONITORING"
          to: "BATTERY_LOW_ENGINE_START"
          trigger: "battery_critical"

      # Verify output signal
      - expect:
          path: "Vehicle.Private.Engine.IsStartWithoutIntentionToDrive"
          value: true

      # Log for debugging
      - log:
          message: "Test completed successfully"
          level: "info"
```

### Signal Quality Testing

Test signal quality states to ensure robust behavior:
- `VALID` - Normal operation
- `STALE` - Data old but usable (log warning, continue)
- `INVALID` - Data corrupt (enter safe mode)
- `NOT_AVAILABLE` - Signal lost (enter safe mode)

Example:
```yaml
- inject:
    path: "Vehicle.LowVoltageBattery.CurrentVoltage"
    quality: "NOT_AVAILABLE"
```

## CI/CD Integration

The YAML tests are designed for automated CI/CD pipelines. They can run in Docker-only mode without requiring the application to be compiled separately.

```bash
# Example CI/CD test execution
./build-docker.sh
docker-compose up -d databroker
docker run --network=host kuksa-fixture-runner:latest /tests/battery_protection.yaml
```
