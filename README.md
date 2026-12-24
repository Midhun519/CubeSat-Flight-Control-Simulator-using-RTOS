# CubeSat Flight Computer Simulator

An RTOS-based spacecraft onboard computer simulator for learning real-time scheduling, command and telemetry protocols, operating modes, and fault management.

## Project goals

- Build a deterministic, testable flight-software architecture.
- Model spacecraft subsystems as independent RTOS tasks.
- Implement command, telemetry, acknowledgement, and fault packets.
- Measure task timing, message latency, and recovery behavior.
- Inject failures and verify autonomous transition to a safe state.

## Planned platform

The primary implementation will use C with Zephyr's native simulator. The design will remain portable to an ARM Cortex-M board later.

## First milestone: scheduler and health monitor

The first working version will contain:

- `MissionManagerTask`
- `PowerMonitorTask`
- `ThermalTask`
- `TelemetryTask`
- `FaultManagerTask`
- `WatchdogTask`

The health monitor will track task heartbeats and transition the spacecraft from `NOMINAL` to `SAFE` if a required task misses its deadline.

## Operating modes

```text
BOOT -> SAFE -> NOMINAL
             \-> COMMUNICATION
             \-> LOW_POWER
             \-> EMERGENCY
```

Every mode transition will have an explicit cause, timestamp, and telemetry event.

## Repository structure

```text
app/        Application and RTOS tasks
protocol/   Packet definitions, encoder, decoder, CRC
platform/   RTOS and simulator adapters
tests/      Unit, integration, and fault-injection tests
docs/       Architecture and protocol documentation
tools/      Host-side test and telemetry utilities
```

## Engineering rule

Every feature must have a failure case and a measurement. A task is not considered complete until its timing, error behavior, and tests are documented.
