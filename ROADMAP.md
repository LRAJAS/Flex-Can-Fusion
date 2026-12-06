# FlexCAN — Engineering Roadmap

**Version:** 0.1.0
**Status:** Active — approved by Headquarters
**Language:** C11 only. No Rust. No Cargo. No FFI boundaries.
**Audience:** Project Lead, Chief Systems Architect, Senior Firmware Engineer
**Last Updated:** Post-HQ Review (Market Research Integration)

> This document defines what FlexCAN will build and in what order.
> It covers the engineering track only.
> Commercial and business planning documents are maintained separately.
> See `VISION.md` for why these things are being built.
> See `docs/architecture/ARCHITECTURE.md` for how they are built.
> See `PROJECT_STATE.md` for what is currently complete.

---

## Guiding Principles

**One engineering problem per milestone.**
No milestone attempts to redesign the entire project. Progress is achieved
through many small, reviewable, well-documented improvements.

**Architecture before implementation.**
No implementation begins without an approved architectural brief. The repository
is the source of truth — decisions live in ADRs and documentation, not in
conversation history.

**Portability is the primary value.**
Every engineering decision is evaluated against: does this make FlexCAN more
portable or less? The core must compile and test on any host with
`gcc -std=c11`. No MCU. No vendor SDK. No platform headers.

**Quality discipline begins at M2.**
MISRA-oriented static analysis and documentation standards apply from M2 onward.
Formal certification is a future commercial milestone — the habits enabling it
start now.

---

## Language Architecture

FlexCAN is a **pure C11 middleware library**.

```
┌─────────────────────────────────────┐
│         Application / Example        │
│      examples/sensor_fusion/         │
└──────────────┬──────────────────────┘
               │  #include "flexcan.h"
┌──────────────▼──────────────────────┐
│          PUBLIC API                  │
│           include/                   │
│  flexcan.h · flexcan_types.h         │
│  flexcan_controller.h (VTable)       │
│  flexcan_error.h · flexcan_config.h  │
└──────────────┬──────────────────────┘
               │
     ┌─────────┴──────────┐
     ▼                    ▼
┌─────────────┐   ┌───────────────────┐
│    CORE     │   │   CONTROLLERS     │
│  core/      │   │ controllers/      │
│ can_frame   │   │ mcp2515/ (C)      │
│ can_error   │   │ future: bxCAN     │
│ can_timing  │   │ future: FDCAN     │
└──────┬──────┘   └────────┬──────────┘
       │                   │
       └─────────┬─────────┘
                 ▼
┌────────────────────────────────────┐
│           HAL INTERFACE            │
│        hal/hal_interface.h         │
│  hal_spi_t · hal_gpio_t            │
│  hal_timer_t · hal_i2c_t           │
│   (C function pointer structs)     │
└────────────────┬───────────────────┘
                 ▼
┌────────────────────────────────────┐
│         PLATFORM HAL               │
│      hal/stm32f4/  hal/rp2350/     │
│  STM32CubeF4 · Pico SDK            │
└────────────────────────────────────┘
```

The core compiles on Linux with `gcc -std=c11`. No MCU required.
No Rust. No Cargo. No FFI. No dynamic memory allocation.

---

## Milestone Status Overview

| Milestone | Title | Status |
|---|---|---|
| M0 | Repository Foundation | ✅ Complete |
| M1 | Phase 1 Repository Refactor | ✅ Complete |
| M2 | Unified Controller Interface (C VTable) | ✅ Complete |
| M3 | STM32F407 Hardware Bring-Up | 🔄 In Progress (hibernating) |
| M4a | micro-ROS Reference Integration | 🔲 Planned |
| M4b | DroneCAN / Cyphal Integration | ⏸ Deferred — after M4a proves architecture |
| M5 | RP2350 HAL Port | 🔲 Planned |
| M6 | RTOS Integration Layer | 🔲 Planned — evaluation required |
| M7 | CAN-FD Support | 🔲 Planned — ADR required |

---

## Completed Milestones

### M0 — Repository Foundation ✅

**Delivered:**
- Project vision and scope defined
- Twelve constitutional rules established
- Development workflow defined
- Documentation hierarchy established
- Initial codebase imported and audited

---

### M1 — Phase 1 Repository Refactor ✅

**Delivered:**
- `include/` public API surface (5 headers)
- Application code isolated to `examples/sensor_fusion/`
- `core/` stripped of all application concerns
- `controllers/` created (renamed from `drivers/`)
- RP2350, RTOS, sensor fusion, MPU-6050 removed from core
- 6 core unit tests passing on host, zero compiler warnings
- Timing configurations mathematically verified and corrected
- Documentation: VISION.md, ARCHITECTURE.md, ADR-0001

**Verified:**
```
cmake -DTARGET_PLATFORM=host && make && ctest
100% tests passed (6/6)
```

---

## Planned Milestones

### M2 — Unified Controller Interface (C VTable) ✅

**Purpose:**
Wire the MCP2515 driver to implement `flexcan_controller_ops_t` — the pure C
function pointer vtable. Application code uses only `flexcan_controller_t` and
never calls `mcp2515_*` functions directly.

**Goal:**
A working `include/flexcan_controller.h` defining the VTable. The MCP2515 driver
adapted to fill it. Application code calls only `ctrl->ops->transmit(ctrl, &frame)`.
All 6 host tests continue to pass.

**Scope:**
- `include/flexcan_controller.h` — VTable definition:
  - `flexcan_status_t` enum (standardized return codes)
  - `flexcan_filter_t` struct
  - `flexcan_controller_ops_t` function pointer struct
  - `flexcan_controller_t` with `ops` pointer and `void *ctx`
- `controllers/mcp2515/mcp2515.c` — adapted to implement the VTable in C
- `mcp2515_get_controller()` — populates a `flexcan_controller_t`
- All internal results mapped to `flexcan_status_t`
- MISRA-oriented static analysis from this milestone onward
- `docs/guides/WritingControllers.md` — complete after interface is stable

**Acceptance criteria:**
- Application code uses only `ctrl->ops->*` calls — no direct `mcp2515_*` visible
- `cmake -DTARGET_PLATFORM=host && make && ctest` passes
- Zero compiler warnings with `-Wall -Wextra`
- Single `flexcan_status_t` return type throughout the public API

**Out of scope:**
- Hardware bring-up (M3)
- RP2350 (M5)
- RTOS (M6)
- Formal MISRA audit (commercial milestone)

---

### M3 — STM32F407 Hardware Bring-Up

**Purpose:**
First successful CAN frame on real silicon. Validates the full C stack:
core + VTable controller + C HAL on STM32F407.

**Scope:**
- Compile full target with STM32CubeF4 SDK
- UART output confirming 168MHz boot
- MCP2515 CANSTAT register read via SPI
- Single CAN frame transmitted and received
- All hardware pin assignments documented
- `docs/guides/Building.md` complete

**Acceptance criteria:**
- CAN frame with known ID confirmed on physical bus
- Frame bytes match host-test prediction

---

### M4a — micro-ROS Reference Integration

**Purpose:**
Establish FlexCAN as a viable CAN transport layer for the ROS 2 / micro-ROS
ecosystem. First external-facing integration.

**Scope:**
- Reference transport: `flexcan_controller_t` as CAN driver for Micro XRCE-DDS
- Documented sequence diagram
- Zero changes to `core/` or `include/`

**Gate for M4b:**
M4b begins only after M4a proves the VTable interface generalizes without
structural changes.

---

### M4b — DroneCAN / Cyphal Integration *(deferred)*

**Status:** Deferred until M4a proves the architecture.

---

### M5 — RP2350 HAL Port

**Purpose:**
Second hardware platform — proves the portability claim.

**Controlled-change rule:**
Any change to `core/` or `controllers/mcp2515/mcp2515.c` required by the
RP2350 port is an architectural signal. Work stops. An ADR is written. Change
is approved before proceeding.

**Deliverables:**
- `hal/rp2350/` C implementation (Pico SDK)
- `docs/guides/Porting.md`

---

### M6 — RTOS Integration Layer

**Purpose:**
Optional FreeRTOS support as a non-invasive, opt-in layer.

**Prerequisite — evaluation first:**
FreeRTOS vs alternative evaluated against FlexCAN's actual requirements before
scope is written. Documented in `docs/architecture/rtos-evaluation.md`.

---

### M7 — CAN-FD Support

**Purpose:**
Extend to CAN-FD (64-byte payloads, flexible bitrate).

**ADR required before implementation begins.**
Version bump to 0.2.0 — this is a breaking public API change.

---

## Technology Horizon

| Item | Concrete Trigger |
|---|---|
| CAN XL | After M7, when production board with CAN XL hardware identified |
| RISC-V HAL | After M5, named board + external team request |
| J1939 layer | After M7 + commercial milestone approval |
| CANopen layer | After J1939 |
| MISRA C:2023 audit | Commercial milestone |
| ISO 26262 SEooC | Commercial milestone |

---

## Governance Notes

- **No Rust. No Cargo. No FFI boundaries. No dynamic allocation. Ever.**
- **M7 requires an ADR before implementation begins.**
- **M4b is deferred until M4a proves the architecture.**
- **M6 scope undefined until evaluation is complete.**
- **The repository is the source of truth.**
