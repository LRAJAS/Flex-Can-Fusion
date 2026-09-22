# FlexCAN — Engineering Roadmap

**Version:** 0.1.0
**Status:** Active — approved by Headquarters post-market research review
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
No milestone attempts to redesign the entire project. Progress is achieved through many small, reviewable, well-documented improvements.

**Architecture before implementation.**
No implementation begins without an approved architectural brief. The repository is the source of truth — decisions live in ADRs and documentation, not in conversation history.

**Portability is the primary value.**
Every engineering decision is evaluated against the question: does this make FlexCAN more portable or less? The core must compile and test on any host without hardware.

**Quality discipline begins at M2a.**
MISRA-oriented static analysis and documentation standards apply from the first line of M2a code. Formal certification is a future commercial milestone — the engineering habits enabling it start now.

---

## Language Architecture

FlexCAN has adopted a dual-language architecture, approved by Headquarters:

```
┌─────────────────────────────────────┐
│          Rust Core                   │
│  Frame logic · Error FSM · Timing   │
│  Unified Controller Interface (Traits│
│  unsafe isolated to FFI boundary     │
│  no_std compatible · no heap         │
└──────────────┬──────────────────────┘
               │  FFI boundary
┌──────────────▼──────────────────────┐
│          C HAL / FFI Layer           │
│  MCU peripherals · SPI · GPIO        │
│  STM32 HAL wrappers · RP2350 SDK     │
└──────────────┬──────────────────────┘
               │
┌──────────────▼──────────────────────┐
│       Hardware Controllers           │
│  MCP2515 (C) · MCP2517FD (C)        │
│  Future: bxCAN · FDCAN · SJA1000    │
└─────────────────────────────────────┘
```

**Rust is the primary language** for all core middleware logic — frame representation, error confinement, bit timing, and the unified controller interface. Rust's trait system is the native expression of the unified controller interface pattern, replacing the C function pointer vtable approach used in the v0.1 prototype.

**C is the secondary language** for hardware-facing code where MCU vendor SDKs, register-level drivers, and existing controller implementations operate. The C layer is called from Rust via a well-defined FFI boundary.

**Implications for the existing codebase:**
The v0.1 C11 prototype in `core/` is a verified reference implementation. The core logic has been tested and proven correct on the host. M2b begins the Rust rewrite of that core, using the C prototype as the specification and the existing unit tests as the acceptance baseline. The C prototype is not discarded — it is the reference that the Rust implementation must match.

---

## Milestone Status Overview

| Milestone | Title | Status |
|---|---|---|
| M0 | Repository Foundation | ✅ Complete |
| M1 | Phase 1 Repository Refactor | ✅ Complete |
| M2a | Rust Architecture + embedded-can Evaluation | 🔲 Next — ADR-0002 required first |
| M2b | Rust Core Implementation + FFI Wiring | 🔲 Planned — follows M2a + FFI Contract |
| M3 | STM32F407 Hardware Bring-Up | 🔲 Planned |
| M4a | micro-ROS Reference Integration | 🔲 Planned |
| M4b | DroneCAN / Cyphal Integration | ⏸ Deferred — begins only after M4a proves the architecture |
| M5 | RP2350 HAL Port | 🔲 Planned |
| M6 | RTOS / Async Integration Layer | 🔲 Planned — evaluation required before scope is defined |
| M7 | CAN-FD Support | 🔲 Planned — ADR required before implementation |

---

## Completed Milestones

### M0 — Repository Foundation ✅

**Delivered:**
- Project vision and scope defined
- Twelve constitutional rules established
- Development workflow defined (HQ + milestone conversations)
- Documentation hierarchy established
- Initial codebase imported and audited

---

### M1 — Phase 1 Repository Refactor ✅

**Delivered:**
- `include/` public API surface (5 headers)
- Application code isolated to `examples/sensor_fusion/`
- `core/` stripped of all application concerns
- `controllers/` folder created (renamed from `drivers/`)
- RP2350, RTOS, sensor fusion, and MPU-6050 removed from core
- 6 core unit tests passing on host with zero compiler warnings
- Timing configurations mathematically verified and corrected
- Documentation suite: VISION.md, ARCHITECTURE.md, ADR-0001

**Verified:**
```
cmake -DTARGET_PLATFORM=host && make && ctest
100% tests passed (6/6)
```

---

## Planned Milestones

### M2a — Rust Architecture and embedded-can Evaluation

**Prerequisite:** ADR-0002 approved before any code is written.

**Purpose:**
Define the Rust crate structure, evaluate the `embedded-can` ecosystem for alignment, design the `CanController` trait interface, and produce a minimal `no_std` skeleton that compiles. No porting of C logic yet — architecture decisions first.

**Goal:**
By the end of M2a every significant design question about the Rust core is answered and documented. M2b implementation is unambiguous and requires no architectural decisions.

**Scope:**

*`embedded-can` evaluation:*
- Audit the `embedded-can` crate traits as they exist at the time of M2a
- Evaluate: does `CanController` extend `embedded-can::nb::Can`, compose with it, or define its own interface with documented justification?
- Decision recorded in ADR-0002 — interoperability consequences must be explicitly stated
- Getting this wrong breaks `embedded-hal` ecosystem compatibility

*Crate skeleton:*
- `flexcan-core`: `no_std`, no heap, zero dependencies outside `core`
- `flexcan-sys`: `bindgen`-generated bindings for `hal_spi_t`, `hal_gpio_t`, `hal_timer_t`
- Both crates compile cleanly for `thumbv7em-none-eabihf` and host
- Public types stubbed with correct signatures: `CanFrame`, `FlexcanStatus`, `CanBusState`, `CanController` trait

*Quality from day one:*
- `clippy` with `#![deny(warnings)]` enabled
- `rustfmt` enforced
- MISRA-oriented static analysis configured for any new C code
- `rustdoc` on all public items, even stubs

**Acceptance criteria:**
- `cargo build --target thumbv7em-none-eabihf` succeeds for both crates
- `cargo test` passes on host (stub implementations)
- `clippy` zero warnings
- `embedded-can` alignment decision recorded in ADR-0002 and approved
- Crate structure diagram added to `docs/architecture/`

**Out of scope:**
- Porting C logic to Rust (M2b)
- MCP2515 FFI wiring (M2b)
- Hardware bring-up (M3)

---

### FFI Contract *(between M2a and M2b)*

**A concise internal document, not a public guide.**
Location: `docs/architecture/ffi-contract.md`
Approved by HQ before M2b begins.

The FFI boundary is the highest-risk point in the architecture. Every `unsafe` block here is a location where Rust's safety guarantees do not hold. This document makes the invariants explicit before code is written, not after bugs appear.

**Contents:**
- **Types that cross the boundary:** which C structs are visible to Rust and how they are represented
- **Lifetime invariants:** what the C caller must guarantee about pointer validity when passing `hal_spi_t*` etc. to Rust
- **Rust-side obligations:** what Rust must verify before calling into C (null checks, initialization state)
- **`unsafe` inventory:** every `unsafe` block that will exist, why each is justified, and the local invariant that makes it sound
- **Testing strategy:** how FFI calls are exercised — mock HAL in host tests, real hardware in M3

---

### M2b — Rust Core Implementation

**Prerequisite:** M2a complete and FFI Contract approved.

**Purpose:**
Port the verified C prototype logic into Rust, wire the MCP2515 C driver via FFI, and achieve host test parity with the C baseline.

**Goal:**
A working `flexcan-core` crate where all core middleware logic is in Rust, the MCP2515 is reachable via the `CanController` trait, and `cargo test` passes with equivalent assertions to the existing `ctest` suite.

**Scope:**

*Core ports (Rust):*
- `CanErrorFsm` — ISO 11898 error confinement state machine (from `can_error.c`)
- `CanTiming` — bit timing configuration, validation, computation (from `can_timing.c`)
- `CanFrame` bit-packing utilities (from `flexcan_types.h` inline functions)
- All types `no_std`, zero heap, verified equivalent to C prototype

*MCP2515 integration:*
- `Mcp2515Controller` struct implementing `CanController` trait
- Delegates to existing `controllers/mcp2515/mcp2515.c` via `flexcan-sys` FFI
- `mcp2515.c` is not rewritten — it is called, not replaced
- FFI contract invariants enforced at the Rust wrapper boundary

*Test parity:*
- `cargo test` on host covers equivalent scenarios to the 6 existing C tests
- Test names reference their C counterparts for traceability
- Bit-packing round-trips, error FSM transitions, timing validation all covered

*Quality:*
- `clippy` zero warnings maintained throughout
- All public items documented with `rustdoc`
- `unsafe` code exists only inside `flexcan-sys`, never in `flexcan-core`
- MISRA-oriented static analysis on any new C code

**Acceptance criteria:**
- `cargo test` passes on host with equivalent coverage to C baseline
- Application layer uses only `CanController` trait — no direct `mcp2515_*` calls visible above the FFI layer
- Single `CanBusState` type throughout — no duplicate types
- All `unsafe` code is confined to `flexcan-sys` per the FFI contract
- `docs/guides/WritingControllers.md` complete and reviewed (controller interface now stable)

**Out of scope:**
- Hardware bring-up (M3)
- RP2350 (M5)
- RTOS (M6)
- Formal MISRA audit

---

### M3 — STM32F407 Hardware Bring-Up

**Purpose:**
Validate the full stack — Rust core, C FFI/HAL, MCP2515 C driver — on physical STM32F407 hardware. This is the first milestone where software meets silicon.

**Goal:**
Transmit and receive a verified CAN frame on the physical bus. Confirm that the Rust-to-C FFI stack functions correctly under real hardware constraints.

**Scope:**
- Compile the full stack (`flexcan-core` + `flexcan-sys` + MCP2515 C driver) for Cortex-M4F target
- STM32F407 HAL (C) provides SPI, GPIO, Timer implementations passed via FFI
- Smoke test: UART output confirming 168MHz boot
- MCP2515 register verification: read CANSTAT via SPI to confirm controller presence
- Transmit a single CAN frame with known ID and payload
- Receive the frame via loopback mode or second node
- Verify frame bytes match expected encoding from Rust core
- Document all hardware pin assignments

**Quality:**
- MISRA-oriented static analysis continues on all new C code
- Hardware test results documented in `docs/` as a bring-up report
- Any issues discovered at the FFI boundary or timing layer are raised as architectural observations before being fixed

**Acceptance criteria:**
- A CAN frame with known ID and payload is confirmed on the physical bus
- Frame content matches the encoding predicted by host unit tests
- UART output confirms correct boot and initialization sequence

**Note:**
Formal MISRA C:2023 compliance audit (commercial milestone C4) does not block this milestone. MISRA discipline is applied; formal certification is deferred.

---

### M4a — micro-ROS Reference Integration

**Purpose:**
Establish FlexCAN as a viable CAN transport for the ROS 2 / micro-ROS ecosystem. This is the beachhead market's primary technical artifact and the proof-of-concept for the integration architecture.

**Goal:**
A documented, working reference transport layer showing FlexCAN's `CanController` trait driving Micro XRCE-DDS. This is the first external-facing integration and must be good enough to present at a conference and invite community replication.

**Scope:**
- Reference transport: FlexCAN `CanController` trait as the CAN driver for Micro XRCE-DDS
- Compiles and runs on STM32F407 (M3 hardware)
- Sequence diagram: ROS 2 node → XRCE-DDS → FlexCAN → CAN bus
- Integration documented in `examples/micro_ros/` with a reproduction guide
- Zero changes to `flexcan-core` or `flexcan-sys`
- `examples/sensor_fusion/tests/` created (resolves open flag F4 from M1)

**Acceptance criteria:**
- A ROS 2 message is serialized, transmitted as a CAN frame via FlexCAN, received, and deserialized
- No middleware crate changes required to support the integration
- Documentation is sufficient for an external engineer to reproduce independently

**Gate for M4b:**
M4b does not begin until M4a is complete and HQ confirms the `CanController` trait interface generalizes cleanly to a second protocol without structural changes. If the trait requires modification after M4a, that change is reviewed and approved before M4b is scoped.

---

### M4b — DroneCAN / Cyphal Integration *(explicitly deferred)*

**Status: Deferred. Does not begin until M4a proves the architecture.**

**Purpose:**
Confirm that the integration model established in M4a is genuinely reusable — the same `CanController` trait, a different protocol, zero middleware changes.

**Condition for activation:**
M4a is complete, all acceptance criteria are met, and HQ has confirmed that the trait interface requires no structural modification to support a second protocol integration.

**Scope (indicative — finalized when activated):**
- Reference transport for DroneCAN (ArduPilot ecosystem)
- Reference transport for Cyphal / UAVCAN v1 (PX4 ecosystem)
- Both documented in `examples/dronecan/` and `examples/cyphal/`
- Zero changes to middleware crates

---

### M5 — RP2350 HAL Port

**Purpose:**
Prove the portability claim with a second hardware platform. The Rust core should not require changes — but if it does, those changes must be minimal, justified, and reviewed before implementation.

**Goal:**
Add RP2350 as a supported platform by implementing the C HAL using the Pico SDK. Any required changes to `flexcan-core` are an architectural signal, not a failure — they are raised, reviewed, and recorded in an ADR before proceeding.

**Scope:**
- `hal/rp2350/` C implementation: PIO SPI, GPIO, Timer using Pico SDK
- RP2350 Cargo/CMake target builds cleanly
- Sensor fusion example compiles and runs on RP2350
- CAN frame originating from RP2350 received by STM32F407 — identical payload
- All host unit tests continue to pass unchanged

**Controlled-change rule:**
If porting to RP2350 requires any change to `flexcan-core` or `controllers/mcp2515/mcp2515.c`, work stops. The required change is reported to HQ as an architectural observation. An ADR is written. The change is approved before implementation continues. Changes that require modifying `flexcan-core` to support a second platform indicate a portability gap in the architecture — that is valuable information and must not be silently fixed.

**Deliverables:**
- `docs/guides/Porting.md` — written now, because two real platforms exist to document from

**Acceptance criteria:**
- RP2350 target compiles and runs the sensor fusion example
- Cross-platform CAN frame parity confirmed on real hardware
- Any `flexcan-core` changes are covered by an approved ADR
- `Porting.md` complete and reviewed

**ADR required if:** Any change to `hal/hal_interface.h`, `flexcan-core`, or `mcp2515.c` is needed.

---

### M6 — RTOS / Async Integration Layer

**Purpose:**
Add optional RTOS or async-executor support as a non-invasive, opt-in layer. The bare-metal core must remain fully functional and unaffected.

**Prerequisite — RTOS / Async evaluation:**
Before M6 scope is finalized, a structured evaluation must be conducted and documented in `docs/architecture/rtos-evaluation.md`. The evaluation assesses both candidates against FlexCAN's actual requirements — not ecosystem reputation.

*Evaluation must cover:*

| Criterion | FreeRTOS | Embassy (async Rust) |
|---|---|---|
| Rust integration quality | `freertos-rust` binding maturity | Native async, no bindings needed |
| C HAL layer interaction | Interop with existing C FFI layer | `unsafe` FFI still required for C HAL |
| STM32F407 + RP2350 support | Mature, well-tested | Growing, HAL support varies |
| Beachhead market fit | Used in ROS 2 / micro-ROS contexts | Growing in UAV / robotics |
| Memory model | Static task stacks | Async stack-less tasks |
| Complexity vs. FlexCAN needs | Known quantity, C-era design | Modern, but steeper learning curve |

*Decision criteria:* What does FlexCAN actually need from an RTOS or async runtime? List the requirements explicitly before evaluating against them. The evaluation document is reviewed and approved by HQ before M6 implementation scope is written.

**Goal (after evaluation):**
Demonstrate that RTOS or async integration is opt-in and non-invasive. Bare-metal and RTOS/async builds must produce identical CAN output.

**Scope (indicative — finalized after evaluation):**
- Integration guarded by a Cargo feature flag
- Task/async structure demonstrated in `examples/`: CAN TX, CAN RX
- Bare-metal path verified unaffected
- Integration documented in `docs/guides/`

**Acceptance criteria:**
- RTOS/async and bare-metal builds produce identical CAN output
- `flexcan-core` has zero RTOS or async executor dependency in `Cargo.toml`
- Evaluation document approved before implementation begins

---

### M7 — CAN-FD Support

**Purpose:**
Extend FlexCAN to support CAN-FD — 64-byte payloads, flexible bitrate. Required by the robotics and autonomous systems markets that are already deploying CAN-FD in production hardware.

**Goal:**
Add CAN-FD support to the Rust core and a new CAN-FD capable controller port (MCP2517FD), maintaining full backward compatibility with CAN 2.0.

**Scope:**
- `CanFdFrame` type added to `flexcan-core`
- `CanController` trait extended with optional FD operations (backward compatible)
- `controllers/mcp2517fd/` — new C controller port for MCP2517FD
- Dual-rate bit timing: arbitration phase + data phase configurations
- Host-buildable unit tests for FD frame encoding
- CAN 2.0 code paths verified unaffected

**Version:** 0.2.0 — CAN-FD extension is a breaking public API change requiring a version bump.

**ADR required:** Must be approved before implementation begins. ADR must cover:
- Public API extension strategy (backward compatibility contract)
- Version bump justification
- CAN-FD controller selection rationale

**CAN XL:** Remains a future technology horizon item. Not in scope for M7 or any currently scheduled milestone. Will be re-evaluated after CAN XL market adoption data is available.

---

## Technology Horizon

Items below are informed by market research but are not scheduled milestones. They require dedicated planning when the time comes.

| Item | Concrete Trigger | Rationale |
|---|---|---|
| CAN XL support | After CAN-FD (M7), and when a production target board with CAN XL hardware is identified | 2048-byte payloads; extends CAN lifecycle to 2030s; not yet in beachhead hardware |
| RISC-V HAL port | After RP2350 (M5), AND a specific named RISC-V board with SPI-accessible CAN controller is identified, AND at least one external team has requested it | Removes ARM dependency; strengthens portability story |
| J1939 protocol layer | After M7 complete, with separate commercial milestone approval | Agricultural and commercial vehicle market; high revenue potential |
| CANopen layer | After J1939 | Industrial automation; proven demand |
| Embedded Rust bindings for C consumers | After M2b public API is confirmed stable | Extends reach to teams unable to migrate fully to Rust |
| Formal MISRA C:2023 audit | Commercial milestone; not an engineering gate | Prerequisite for enterprise sales conversations |
| ISO 26262 SEooC gap analysis | Commercial milestone | Long-term commercial pathway; not immediate work |

---

## What This Roadmap Does Not Cover

- Commercial licensing structure, pricing, or legal framework — separate business document
- Marketing, community strategy, or go-to-market activities — separate planning artifact
- Protocol-layer implementations not explicitly listed above
- Sensor drivers, sensor fusion algorithms, or application-level logic
- Any feature outside the CAN bus transport domain

---

## Governance Notes

- **ADR-0002 must be approved before M2a implementation begins.** No exceptions.
- **M7 requires its own ADR before implementation begins.** No exceptions.
- **M4b is explicitly deferred.** It does not begin until M4a proves the integration architecture is reusable without structural changes to the middleware.
- **M6 scope is not defined until the RTOS/Async evaluation is complete and approved.**
- **M5 uses a controlled-change rule, not a zero-change rule.** Any change to core required by the RP2350 port is an architectural signal — it is reported, reviewed, and recorded in an ADR before implementation continues.
- **Competitor claims require exhaustive verification before any public assertion.** The market research identifies a gap; verification must be complete before FlexCAN publicly claims uniqueness.
- **The repository is the source of truth.** No decision exists only in a conversation.
