# CubeSat OBC Simulator — Final Engineering Report

## Architecture

```text
          Ground Station CLI (tools/gs_cli.py)
                        |
          Custom Binary Protocol (CRC-16)
                        |
            Virtual Spacecraft Bus (vbus)
                        |
          +-------------+-------------+
          |             |             |
      Power Task   Thermal Task   Command Handler
      (prio 5)      (prio 6)      (pure C)
          |             |             |
          +-----> sensor_msgq <-------+
                        |
                  Telemetry Task
                    (prio 7)
                        |
                  Fault Manager
                   (prio 3)
                        |
                  Health Monitor
                   (prio 4)
```

## Fault-Injection & Recovery Matrix

| Fault Scenario | Trigger | Severity | Action | Verified By |
|---|---|---|---|---|
| Queue overflow | Slow consumer / full `k_msgq` | WARNING | Explicit `-42` (`-ENOMSG`) drop log & counter | Phase 2 live run |
| Hung subsystem | `thermal_task` stops heartbeats | CRITICAL | Latch `FAULT_BIT_TASK_HANG`, `NOMINAL -> SAFE`, emit `FAULT` frame | Live `native_sim` run |
| Low battery | `< 7000 mV` | CRITICAL | Latch `FAULT_BIT_LOW_BATTERY`, request `SAFE` | `test_cmd_and_fault` |
| Overheating / invalid temp | `> 60 C`, `< -40 C`, or `> 125 C` | CRITICAL | Latch `FAULT_BIT_OVERHEAT`, request `SAFE` | `test_cmd_and_fault` |
| Corrupt frame | Single-bit flip | WARNING | Reject with `PROTO_ERR_BAD_CRC` | `test_protocol`, `test_virtual_bus`, `gs_cli.py` |
| Packet loss / dup / delay | `bus_fault_config` | WARNING | Deterministic drop/dup/hold tracking | `test_virtual_bus` |
| Forbidden transition | `-> BOOT` or `NOMINAL` while latched | — | Reject with `ACK_ERR_FORBIDDEN` / `ACK_ERR_FAULT_LATCHED` | `test_mission_sm`, `test_cmd_and_fault` |

## Measured Timing (`native_sim` on WSL2 Ubuntu 24.04)

| Metric | Measured Value | Notes |
|---|---|---|
| Relative `k_sleep(500 ms)` drift | `+10 ms / cycle` | Due to 100 Hz (10 ms) system tick rounding |
| Absolute `K_TIMEOUT_ABS_MS` drift | `0 ms / cycle` | Eliminates cumulative drift |
| `thermal_task` hang detection | `2440 ms` from last beat | Limit `2200 ms`, monitor period `250 ms` |
| Fault Manager reaction (`NOMINAL -> SAFE`) | `110 ms` | Priority 3 reacts on next 250 ms tick |
| Binary `FAULT` frame decode (CRC OK) | `450 ms` | Drained on next Telemetry cycle |

## Limitations of Host Simulation (`native_sim`)
- Timing reflects the Linux/WSL2 host scheduler and Zephyr's simulated 100 Hz tick, not hard real-time Cortex-M hardware interrupts or flash wait states.
- No physical UART/CAN/I2C/SPI electrical noise or watchdog peripheral resets are modeled.
- Pure C core modules (`protocol`, `virtual_bus`, `mission_sm`, `cmd_handler`, `fault_manager`) have zero Zephyr dependencies and are ready for future Cortex-M porting.
