# CubeSat Onboard Computer (OBC) Simulator

Software-only simulation of a CubeSat flight computer built with **Zephyr RTOS** (`native_sim`) and **C**, developed on Windows with **WSL2 (Ubuntu 24.04)**.

## Architecture

- **Pure C portable core** (zero Zephyr dependencies, host-tested with ASan/UBSan):
  - `src/protocol.h` / `src/protocol.c` — Custom binary framing with big-endian serialization and CRC-16/CCITT-FALSE (see [docs/PROTOCOL.md](docs/PROTOCOL.md)). *Not CCSDS-compliant.*
  - `src/virtual_bus.h` / `src/virtual_bus.c` — Fixed-size ring buffer bus with deterministic loss, single-bit corruption, duplicate, and delay fault injection.
  - `src/mission_sm.h` / `src/mission_sm.c` — Operating mode state machine (`BOOT`, `SAFE`, `NOMINAL`) with transition reasons and latched critical faults.
  - `src/cmd_handler.h` / `src/cmd_handler.c` — Validates ground commands (`PING`, `GET_STATUS`, `SET_MODE`, `CLEAR_FAULTS`, `INJECT_FAULT`) and builds binary `ACK` packets.
  - `src/fault_manager.h` / `src/fault_manager.c` — Evaluates low battery, overheating/invalid temperature, hung tasks, and comms faults.
- **Zephyr RTOS application**:
  - `src/health_monitor.h` / `src/health_monitor.c` — Priority-4 heartbeat monitor detecting hung tasks and reporting elapsed timeout.
  - `src/main.c` — Integrates Power, Thermal, Telemetry, Health Monitor, Fault Manager, Virtual Bus, and Mission Manager.
- **Automated Tests & Tooling**:
  - Host C unit tests (`tests/test_protocol.c`, `tests/test_virtual_bus.c`, `tests/test_mission_sm.c`, `tests/test_cmd_and_fault.c`)
  - **Zephyr Ztest RTOS suite** (`tests/ztest_obc/`)
  - **Python Ground Station CLI** (`tools/gs_cli.py`)
  - **CI** (`.github/workflows/ci.yml`) and **Final Report** (`docs/FINAL_REPORT.md`)

## Build & Run (WSL2 Ubuntu 24.04)

```bash
source ~/zephyrproject/.venv/bin/activate
export ZEPHYR_BASE=~/zephyrproject/zephyr
export ZEPHYR_TOOLCHAIN_VARIANT=host
cd ~/cubesat-obc-sim

west build -b native_sim .
timeout 6s ./build/zephyr/zephyr.exe
```

## Run Zephyr Ztest Suite (inside `native_sim`)

```bash
west build -p always -b native_sim -d build_ztest tests/ztest_obc
./build_ztest/zephyr/zephyr.exe
```

## Run Host C Unit Tests (ASan + UBSan) & Python CLI

```bash
gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g \
  src/protocol.c tests/test_protocol.c -o /tmp/test_protocol && /tmp/test_protocol

gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g \
  src/protocol.c src/virtual_bus.c tests/test_virtual_bus.c -o /tmp/test_virtual_bus && /tmp/test_virtual_bus

gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g \
  src/mission_sm.c tests/test_mission_sm.c -o /tmp/test_mission_sm && /tmp/test_mission_sm

gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g \
  src/mission_sm.c src/cmd_handler.c src/fault_manager.c tests/test_cmd_and_fault.c -o /tmp/test_cmd_and_fault && /tmp/test_cmd_and_fault

python3 tools/gs_cli.py selftest
```

## Measured FDIR Timeline (`native_sim` Host Run)

Note: timings on `native_sim` are host-dependent and reflect Zephyr's default 100 Hz (10 ms) system tick.

| Event | Uptime | Delta |
|-------|-------:|------:|
| Last `thermal_task` heartbeat before simulated hang | `2060 ms` | — |
| Health Monitor detects missed heartbeat (`> 2200 ms`) | `4500 ms` | `+2440 ms` |
| Fault Manager latches `0x04` and transitions `NOMINAL -> SAFE` | `4610 ms` | `+110 ms` |
| Binary `FAULT` frame decoded with valid CRC-16 | `5060 ms` | `+450 ms` |
