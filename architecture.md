# Initial Architecture

## Components

The simulator models a flight computer rather than physical hardware. Subsystems communicate through an in-process virtual spacecraft bus. The bus can later be replaced by UART, CAN, Ethernet, or a spacecraft radio link without changing application behavior.

### Mission manager

Owns the spacecraft operating mode and accepts validated high-level commands.

### Power monitor

Publishes battery voltage, current, state of charge, and power warnings at a fixed period.

### Thermal monitor

Publishes temperatures and raises an over-temperature event when limits are exceeded.

### Telemetry task

Packages health and subsystem data into protocol packets at scheduled intervals.

### Fault manager

Consumes fault events, applies severity rules, records the fault, and requests a safe mode when required.

### Watchdog task

Tracks heartbeats from required tasks and detects missed deadlines.

## Initial timing budget

| Task | Period | Priority | Deadline |
|---|---:|---:|---:|
| Fault manager | 20 ms | High | 10 ms |
| Power monitor | 100 ms | Medium | 50 ms |
| Thermal monitor | 100 ms | Medium | 50 ms |
| Telemetry | 1000 ms | Low | 200 ms |
| Watchdog | 500 ms | High | 25 ms |

These values are an initial design hypothesis. They must be measured and revised after implementation.

## Safety behavior

The first version treats these as safe-mode triggers:

- Missed heartbeat from a required task
- Critical battery warning
- Critical temperature warning
- Repeated malformed command packets

Safe mode disables nonessential mission activity, keeps health monitoring active, and emits a fault telemetry event.
