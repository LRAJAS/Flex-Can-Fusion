# FlexCAN (Flex-Can-Fusion)

> **Portable, Hardware-Independent CAN Bus Middleware for Embedded Systems & Robotics**

[![Version](https://img.shields.io/badge/version-0.1.0-blue.svg)](ROADMAP.md)
[![Rust](https://img.shields.io/badge/Rust-no__std-orange.svg)](docs/adr/ADR-0002-rust-core-architecture.md)
[![C](https://img.shields.io/badge/C-C11-green.svg)](ROADMAP.md)
[![Milestone](https://img.shields.io/badge/Milestone-M2a%20(Active)-yellow.svg)](docs/plans/M2a-implementation-plan.md)

---

## Executive Summary

Writing reliable, portable CAN firmware in embedded systems is notoriously difficult. CAN code is often tightly coupled to a specific MCU vendor's HAL library, mixed with application-layer sensor logic, and testable only on real hardware.

**FlexCAN breaks this pattern.**

The core logic of CAN communication — frame representation, the ISO 11898 error confinement state machine, and bit timing calculations — does not depend on any specific microcontroller. A CAN frame is a CAN frame whether running on an STM32 bxCAN, an MCP2515 over SPI, or an RP2350. FlexCAN decouples the universal transport logic from silicon-specific drivers, providing a portable, testable, and robust CAN middleware layer.

For full architectural motivations, read [VISION.md](VISION.md).

---

## Guiding Principles

1. **Portability is the Primary Value:**
   The core middleware must compile and be 100% testable on any host machine without requiring physical hardware.
2. **Architecture Before Implementation:**
   No code is written without an approved architectural brief. Decisions live in Architecture Decision Records (ADRs) within the repository, not in ephemeral conversation histories.
3. **One Engineering Problem Per Milestone:**
   Progress is achieved through small, reviewable, and well-documented steps rather than massive, unverified redesigns.
4. **Safety & Zero Allocations:**
   * `#![no_std]` and zero dynamic memory allocation (`no heap`, no `malloc`).
   * `#![forbid(unsafe_code)]` enforced at compile time for all core middleware logic.
   * All `unsafe` code is strictly isolated to the FFI boundary (`flexcan-sys`).
5. **Clear Boundaries:**
   FlexCAN will **never** contain sensor drivers, IMU algorithms, or required RTOS dependencies. The core works in a bare-metal polling loop out of the box.

---

## Dual-Language Architecture

FlexCAN adopts a dual-language stack balancing memory safety with real-world embedded hardware support:

```
┌────────────────────────────────────────────────────────┐
│                   flexcan-core (Rust)                  │
│  - Pure safe Rust: #![no_std], #![forbid(unsafe_code)] │
│  - Portable CanFrame & CanBusState types               │
│  - ISO 11898 Error Confinement State Machine           │
│  - Bit Timing Calculations & Validation                │
│  - Unified CanController Trait Interface               │
│  - Implements embedded_can::Frame                      │
└───────────────────────────┬────────────────────────────┘
                            │ FFI Boundary (Safe API)
┌───────────────────────────▼────────────────────────────┐
│                    flexcan-sys (Rust / C)              │
│  - Unsafe FFI wrappers & C ABI bindings                │
│  - Hand-written safe wrappers for HAL function tables  │
│  - Controller adapters (e.g. Mcp2515Controller)        │
└───────────────────────────┬────────────────────────────┘
                            │ C HAL Interface
┌───────────────────────────▼────────────────────────────┐
│                Hardware Controllers & MCU HAL          │
│  - MCP2515 (C driver), MCP2517FD (CAN-FD)              │
│  - MCU HAL: STM32F407 (C), RP2350 Pico SDK (C)         │
└────────────────────────────────────────────────────────┘
```

* **`flexcan-core` (Rust):** Houses all hardware-independent middleware logic. Strictly verified on host machines with unit tests.
* **`flexcan-sys` (Rust/C FFI):** Bridges the safe Rust controller trait to the C HAL and register-level drivers. All `unsafe` blocks are documented and audited here.
* **Hardware Layer (C):** Leverages vendor SDKs and tested silicon drivers without polluting the core logic.

---

## Repository Structure

```text
Flex-CAN/
├── .gitignore                               # Ignore rules for Rust & C/CMake artifacts
├── README.md                                # Project overview and guide (this document)
├── VISION.md                                # Vision, philosophy, and architectural boundaries
├── ROADMAP.md                               # Canonical engineering roadmap (M0 to M7)
└── docs/
    ├── adr/
    │   └── ADR-0002-rust-core-architecture.md  # Rust core architecture & trait design ADR
    └── plans/
        └── M2a-implementation-plan.md       # Step-by-step implementation plan for Milestone 2a
```

*Upcoming crate structure (during M2a/M2b):*
* `crates/flexcan-core/` — Safe Rust core library (`no_std`).
* `crates/flexcan-sys/` — FFI bridge and C HAL bindings.
* `controllers/` — C-based hardware controller drivers (e.g., MCP2515).
* `examples/` — Integration and reference examples (micro-ROS, sensor fusion).

---

## Milestone Roadmap

| Milestone | Title | Status | Primary Focus |
|---|---|---|---|
| **M0** | Repository Foundation | ✅ Complete | Vision, constitutional rules, documentation hierarchy |
| **M1** | Phase 1 Repository Refactor | ✅ Complete | C reference prototype, clean API boundary, 6 host tests |
| **M2a** | Rust Architecture & `embedded-can` | 🟡 Active | Crate skeletons, trait design, ABI layout verification |
| **FFI** | FFI Safety Contract | 🔲 Queued | Rigorous audit and specification of the C/Rust boundary |
| **M2b** | Rust Core Implementation | 🔲 Planned | Core logic port to Rust, MCP2515 FFI wiring, host test parity |
| **M3** | STM32F407 Hardware Bring-Up | 🔲 Planned | First silicon verification, physical CAN frame TX/RX |
| **M4a** | micro-ROS Reference Integration | 🔲 Planned | Micro XRCE-DDS CAN transport reference implementation |
| **M4b** | DroneCAN / Cyphal Integration | ⏸ Deferred | Secondary protocol validation (contingent on M4a) |
| **M5** | RP2350 HAL Port | 🔲 Planned | Second silicon target, portability proof |
| **M6** | RTOS / Async Integration Layer | 🔲 Planned | Opt-in FreeRTOS / Embassy integration |
| **M7** | CAN-FD Support | 🔲 Planned | 64-byte payloads, MCP2517FD, version 0.2.0 |

See [ROADMAP.md](ROADMAP.md) for full milestone details and technology horizons.

---

## Current Status: Milestone 2a

The project is currently executing **Milestone 2a (Rust Architecture and `embedded-can` Evaluation)**:
1. Setting up the dual-crate layout (`flexcan-core` and `flexcan-sys`).
2. Defining core types (`CanFrame`, `CanBusState`, `FlexcanStatus`, `CanFilter`).
3. Prototyping the `CanController` trait and evaluating `embedded-can` interoperability.
4. Verifying C/Rust ABI alignment for HAL function tables (`ctest2` / `build.rs`).
5. Auditing `Send` / `Sync` safety semantics for hardware controller handles.

Follow along in [docs/plans/M2a-implementation-plan.md](docs/plans/M2a-implementation-plan.md).

---

## License

Distributed under the Apache-2.0 License. See `LICENSE` for more information.
