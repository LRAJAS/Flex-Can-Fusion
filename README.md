# FlexCAN (Flex-Can-Fusion)

> **Portable, Hardware-Independent CAN Bus Middleware for Embedded Systems & Robotics**

[![Standard](https://img.shields.io/badge/C-C11-blue.svg)](ROADMAP.md)
[![Compiler](https://img.shields.io/badge/GCC-13.3%2B%20%7C%20Clang-brightgreen.svg)](CMakeLists.txt)
[![Tests](https://img.shields.io/badge/tests-7%2F7%20passing-success.svg)](tests/unit/test_can_frame.c)
[![Warnings](https://img.shields.io/badge/warnings-zero%20(-Wall%20-Wextra%20-Werror)-success.svg)](CMakeLists.txt)
[![Milestone](https://img.shields.io/badge/milestone-M2%20Complete-brightgreen.svg)](ROADMAP.md)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)

---

## Executive Summary

Writing reliable, portable CAN firmware in embedded systems is notoriously difficult. Typical implementations tightly couple driver code to vendor-specific MCU libraries, entangle application-layer sensor logic into communication stacks, and force verification onto physical silicon.

**FlexCAN breaks this pattern.**

The core logic of CAN communication — frame representation, bit packing, the ISO 11898 error confinement state machine, and bit timing calculations — has nothing to do with which microcontroller is running. A CAN frame is a CAN frame whether driven by an MCP2515 over SPI, an STM32 bxCAN peripheral, or an RP2350. FlexCAN decouples transport logic from silicon-specific drivers, providing an ultra-portable, host-testable C11 middleware layer.

For full architectural motivations and non-negotiable boundaries, see [VISION.md](VISION.md).

---

## Guiding Principles

1. **Portability is the Primary Value:**
   The core must compile and test cleanly on any host machine using standard `gcc -std=c11` without vendor SDKs or hardware headers.
2. **Zero Dynamic Memory Allocation:**
   Real-time embedded systems cannot tolerate heap fragmentation or non-deterministic allocations. FlexCAN uses zero heap allocation (`no malloc`, no dynamic buffers).
3. **Architecture Before Implementation:**
   Decisions live in documented architectural briefs and roadmaps within the repository — the repository is the single source of truth.
4. **One Engineering Problem Per Milestone:**
   Progress is achieved through small, reviewable, well-tested improvements rather than monolithic rewrites.
5. **Clear Separation of Concerns:**
   FlexCAN is middleware. It does not contain sensor drivers (IMUs, temperature sensors), sensor fusion algorithms, or required RTOS dependencies.

---

## Architecture: C VTable Unified Controller Interface

FlexCAN operates as a **pure C11 middleware library** (zero Rust, zero Cargo, zero FFI overhead). Controller polymorphism is achieved through an explicit, clean C function pointer VTable:

```
┌────────────────────────────────────────────────────────┐
│                    Application Code                    │
│   ctrl.ops->init(&ctrl)                                │
│   ctrl.ops->transmit(&ctrl, &frame)                    │
└───────────────────────────┬────────────────────────────┘
                            │ Public Controller API
┌───────────────────────────▼────────────────────────────┐
│                  flexcan_controller_t                  │
│       ops: const flexcan_controller_ops_t *            │
│       ctx: void * (device private context)             │
└───────────────────────────┬────────────────────────────┘
                            │ VTable Function Dispatch
┌───────────────────────────▼────────────────────────────┐
│                flexcan_controller_ops_t                │
│   · init(ctrl)                                         │
│   · transmit(ctrl, frame)                              │
│   · receive(ctrl, frame_out)                           │
│   · get_bus_state(ctrl, state_out)                     │
│   · set_filter(ctrl, index, filter)                    │
│   · deinit(ctrl)                                       │
└───────────────────────────┬────────────────────────────┘
                            │ Static Adapters
┌───────────────────────────▼────────────────────────────┐
│         Hardware Controller Port (e.g. MCP2515)         │
│   vtbl_init()          → mcp2515_init()                │
│   vtbl_transmit()      → mcp2515_transmit() (buffers)  │
│   vtbl_receive()       → mcp2515_receive()             │
│   vtbl_get_bus_state() → error state evaluation        │
│   vtbl_set_filter()    → mcp2515_set_filter()          │
└───────────────────────────┬────────────────────────────┘
                            │ Hardware Abstraction (Injected)
┌───────────────────────────▼────────────────────────────┐
│                      Platform HAL                      │
│        hal_spi_t · hal_gpio_t · hal_timer_t            │
│             (STM32F407, RP2350, Mock HAL)              │
└────────────────────────────────────────────────────────┘
```

### Key Architectural Invariants:
* **Uniform Return Codes:** Every public function returns a standardized `flexcan_status_t` (`FLEXCAN_OK`, `FLEXCAN_ERR_BUFFER_FULL`, `FLEXCAN_ERR_NO_DATA`, `FLEXCAN_ERR_BUS_OFF`, etc.).
* **Non-Blocking Operation:** `transmit()` returns `FLEXCAN_ERR_BUFFER_FULL` if all hardware TX mailboxes are occupied; `receive()` returns `FLEXCAN_ERR_NO_DATA` when the RX FIFO is empty.
* **Injected HAL Dependencies:** Controller drivers never call vendor SDK functions directly. All SPI, GPIO, and timing operations pass through explicit function-pointer structures (`hal_spi_t`, `hal_gpio_t`, `hal_timer_t`), enabling 100% host mock testing.

---

## Repository Structure

```text
Flex-CAN/
├── CMakeLists.txt                # CMake build configuration (host tests & MCU targets)
├── LICENSE                       # Apache 2.0 License
├── README.md                     # Project documentation (this file)
├── ROADMAP.md                    # Engineering roadmap (pure C11, M0–M7)
├── VISION.md                     # Project vision and architectural manifesto
├── .gitignore                    # Build, IDE, and OS ignore rules
├── include/                      # Public API Surface
│   ├── flexcan.h                 # Master include header
│   ├── flexcan_controller.h      # C VTable, flexcan_status_t, flexcan_controller_t
│   ├── flexcan_error.h           # Public bus error definitions
│   └── flexcan_types.h           # CAN frame types and bit-packing utilities
├── core/                         # Hardware-Independent Core Logic
│   └── can_stack/
│       ├── can_frame.c / .h      # CAN frame representation & bounds
│       ├── can_error.c / .h      # ISO 11898 error confinement state machine
│       └── can_timing.c / .h     # Bit timing computation & validation
├── controllers/                  # Hardware Controller Ports
│   └── mcp2515/
│       ├── mcp2515.c             # Full driver + VTable adapter + mcp2515_get_controller()
│       └── mcp2515.h             # Controller-specific structures and register map
├── hal/                          # Hardware Abstraction Layer
│   └── hal_interface.h           # Function pointer tables for SPI, GPIO, and Timers
└── tests/                        # Host-Buildable Test Suite
    └── unit/
        └── test_can_frame.c      # 7/7 unit tests (bit packing, FSM, timing, VTable)
```

---

## Milestone Status

| Milestone | Title | Language | Status | Deliverables / Acceptance |
|---|---|---|---|---|
| **M0** | Repository Foundation | C11 | ✅ Complete | Vision, constitutional rules, documentation structure |
| **M1** | Repository Refactor | C11 | ✅ Complete | Core decoupled from app, timing verified, 6 host tests |
| **M2** | Unified Controller Interface | C11 | ✅ Complete | C VTable interface (`flexcan_controller.h`), MCP2515 adapter, 7/7 tests |
| **M3** | STM32F407 Hardware Bring-Up | C11 | 🔲 Next | First physical silicon verification: TX/RX on physical bus |
| **M4a** | micro-ROS Reference Integration | C11 | 🔲 Planned | Micro XRCE-DDS transport over `flexcan_controller_t` |
| **M4b** | DroneCAN / Cyphal Integration | C11 | ⏸ Deferred | Secondary protocol proof (gated on M4a) |
| **M5** | RP2350 HAL Port | C11 | 🔲 Planned | Second silicon target (Pico SDK), portability proof |
| **M6** | RTOS Integration Layer | C11 | 🔲 Planned | Opt-in FreeRTOS queue/task wrapper |
| **M7** | CAN-FD Support | C11 | 🔲 Planned | 64-byte payloads, MCP2517FD driver, version 0.2.0 |

---

## Building and Running Tests

### Host Unit Tests (No Hardware Required)

You can build and run the test suite directly with any C11 compiler or via CMake:

#### Option A: Direct GCC Compilation
```bash
gcc -std=c11 -Wall -Wextra -Werror -I. -I./include \
    tests/unit/test_can_frame.c \
    core/can_stack/can_error.c \
    core/can_stack/can_timing.c \
    -o test_can_frame

./test_can_frame
```

#### Option B: CMake & CTest
```bash
cmake -B build -DTARGET_PLATFORM=host
cmake --build build
ctest --test-dir build --output-on-failure
```

### Verified Test Results
```text
=== FlexCAN Core Unit Tests ===
  PASS  test_bit_packing
  PASS  test_frame_layout
  PASS  test_error_fsm_transitions
  PASS  test_error_fsm_recovery
  PASS  test_timing_validate
  PASS  test_timing_compute
  PASS  test_vtable_interface
================================
All tests PASSED. (7/7)
```

---

## License

Distributed under the Apache-2.0 License. See [LICENSE](LICENSE) for full details.
