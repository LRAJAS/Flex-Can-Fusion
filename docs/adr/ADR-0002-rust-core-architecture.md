# ADR-0002 — Rust Core Architecture

**Date:** Pre-M2a
**Status:** Draft — Pending Headquarters Review
**Deciders:** Project Lead, Chief Systems Architect
**Implemented by:** Senior Firmware Engineer
**Prerequisite for:** M2a implementation

---

## Context

The ROADMAP.md (approved) establishes Rust as the primary language for all FlexCAN core middleware logic, with C retained as the hardware-facing FFI layer. Before any Rust code is written, the following decisions must be made, documented, and approved:

1. **Crate structure** — how the Rust codebase is organized into crates and what each crate is responsible for
2. **`CanController` trait design** — the unified controller interface that all CAN controller ports implement
3. **`embedded-can` compatibility** — whether and how FlexCAN aligns with the Rust embedded ecosystem's existing CAN traits
4. **FFI boundary and safety contract** — how Rust and C interact, and what safety invariants make that interaction sound
5. **M2a/M2b sequencing rationale** — why the milestone is split and what each half delivers

This ADR answers all five questions. No M2a implementation begins until it is approved.

---

## Decisions

---

### Decision 1 — Crate Structure

**Adopted: Two-crate layout**

```
flexcan-core/          Pure Rust middleware — no_std, no unsafe, no vendor deps
flexcan-sys/           FFI bridge — bindgen bindings + safe wrappers, all unsafe lives here
```

**`flexcan-core`:**
- `#![no_std]`
- `#![forbid(unsafe_code)]` — enforced by the compiler, not convention
- No allocator dependency
- No vendor SDK dependency
- Depends only on: `embedded-can` (see Decision 3)
- Exports: `CanFrame`, `CanBusState`, `FlexcanStatus`, `CanTiming`, `CanErrorFsm`, `CanController` trait

**`flexcan-sys`:**
- Contains all `unsafe` code in the project
- Generated bindings via `bindgen` from `hal_interface.h`
- Hand-written safe wrappers for `hal_spi_t`, `hal_gpio_t`, `hal_timer_t`
- Contains the `Mcp2515Controller` adapter struct implementing `CanController`
- Depends on: `flexcan-core`, C HAL headers

**Why two crates, not one:**
The `#![forbid(unsafe_code)]` attribute on `flexcan-core` is only meaningful if it is a separate crate. If unsafe and safe code live in the same crate, `forbid` can be bypassed with a module-level `#![allow(unsafe_code)]`. The compiler enforces the separation at the crate boundary — not at the module boundary. This is the only reliable way to guarantee that the core logic is provably free of unsafe code.

**Rejected: Three-crate layout** (`flexcan-core`, `flexcan-sys`, `flexcan-hal`):
Premature. A third crate for HAL abstractions adds complexity before there is a second platform to justify it. Revisit at M5 (RP2350) if the single `flexcan-sys` becomes unwieldy.

**Rejected: Single-crate layout:**
`#![forbid(unsafe_code)]` loses enforceability. The safety boundary is a naming convention rather than a compiler-enforced rule. This is insufficient for a library targeting safety-relevant applications.

---

### Decision 2 — `CanController` Trait Design

**Adopted: FlexCAN-defined trait, blocking, with associated Error type**

```rust
/// The unified interface all CAN controller ports must implement.
/// Application code interacts only through this trait — never through
/// controller-specific types (e.g. Mcp2515Controller) directly.
pub trait CanController {
    /// Controller-specific error type.
    type Error: core::fmt::Debug;

    /// Attempt to transmit one frame.
    /// Returns Ok(()) if the frame was accepted into a TX buffer.
    /// Returns Err if no TX buffer is available or the controller
    /// is in a non-transmitting state.
    fn transmit(&mut self, frame: &CanFrame) -> Result<(), Self::Error>;

    /// Attempt to receive one frame.
    /// Returns Ok(Some(frame)) if a frame is available.
    /// Returns Ok(None) if the RX buffer is empty.
    /// Returns Err on hardware fault.
    fn receive(&mut self) -> Result<Option<CanFrame>, Self::Error>;

    /// Return the current bus error state.
    /// This is a pure query — it does not interact with hardware.
    fn bus_state(&self) -> CanBusState;

    /// Set an acceptance filter at the given index.
    /// Accepted index range is controller-specific; out-of-range
    /// returns Err.
    fn set_filter(
        &mut self,
        index: u8,
        filter: CanFilter,
    ) -> Result<(), Self::Error>;
}
```

**Design rationale:**

*Associated Error type:* Each controller has a distinct failure mode. The MCP2515 can fail on SPI timeouts; a native bxCAN peripheral fails differently. Forcing a unified error type at the trait level would lose information or require lossy conversion. An associated type preserves the specific error while keeping the call site generic.

*Blocking API:* The current milestone scope is bare-metal. Async variants are M6 scope. The blocking API is added now; async extension is additive and backward-compatible (an `async fn transmit()` in a separate `AsyncCanController` trait does not break the blocking trait). Designing async now, before the RTOS/Async evaluation is complete, would be speculative.

*`receive()` returns `Option<CanFrame>`:* Non-blocking at the application logic level without requiring the `nb` crate's `WouldBlock` error variant. `Ok(None)` communicates "nothing available" cleanly. This simplifies the application polling loop significantly.

*No `init()` or `deinit()` in the trait:* Initialization is controller-specific and does not generalize cleanly across hardware types. Controllers are initialized through their own concrete `new()` or `init()` methods before being passed to application code as `&mut dyn CanController`. Tear-down follows the same pattern. Adding `init()` to the trait would either force every controller to accept the same initialization parameters (impossible) or accept `()` (meaningless).

**Rejected: `nb`-based non-blocking trait:**
`nb::Result<T, E>` = `Result<T, nb::Error<E>>` where `nb::Error::WouldBlock` signals retry. This is idiomatic in the `embedded-hal 0.x` era but is being phased out in `embedded-hal 1.0` in favor of async. Adopting `nb` now would mean migrating away from it in M6. The `Ok(None)` pattern achieves the same result without the dependency.

**Rejected: Async-first trait:**
M6 RTOS/Async evaluation is not yet complete. The choice between Embassy (async Rust) and FreeRTOS affects whether `async fn` is the right model. Designing the core trait around `async fn` before that evaluation is resolved couples M2a to an unapproved M6 decision.

---

### Decision 3 — `embedded-can` Compatibility

**Adopted: `CanFrame` implements `embedded_can::Frame`; `CanController` is independent with an opt-in adapter**

The `embedded-can` crate (part of the `embedded-hal` 1.0 ecosystem) defines:
- `embedded_can::Frame` — a trait for CAN frame types
- `embedded_can::blocking::Can` — a blocking CAN bus trait
- `embedded_can::nb::Can` — a non-blocking CAN bus trait

**What FlexCAN adopts:**

**FlexCAN's `CanFrame` implements `embedded_can::Frame`.** This is non-negotiable for ecosystem compatibility. Any driver in the `embedded-hal` ecosystem that works with `embedded_can::Frame` will automatically work with `CanFrame`. The cost is zero — `embedded_can::Frame` is a lightweight trait (id and data accessors). The benefit is full interoperability with the embedded Rust driver ecosystem.

**FlexCAN's `CanController` trait does NOT extend `embedded_can::blocking::Can`.**
The `embedded_can::blocking::Can` trait has a single-method design (`transmit()` only, no `receive()`, no filter API). It is insufficient for FlexCAN's use case. FlexCAN defines its own trait (see Decision 2) with full controller management.

**An opt-in adapter is provided.** For any type that implements `embedded_can::blocking::Can`, a blanket adapter will be provided in `flexcan-sys` that wraps it as a `CanController`. This allows existing embedded-hal 1.0 compatible drivers to be used with FlexCAN without modification.

**Rationale:**
The embedded Rust ecosystem is organized around `embedded-hal` traits. A library that ignores these traits loses interoperability with every driver, board support package, and HAL in the ecosystem. The cost of implementing `embedded_can::Frame` is trivially low. Not implementing it requires every user to write conversion code manually.

The `embedded_can::blocking::Can` exclusion is equally deliberate. That trait does not model filter management, bus state, or receive buffering. Extending it would mean FlexCAN's `CanController` inherits a design too narrow for its purpose.

**Rejected: Full `embedded_can::blocking::Can` extension:**
`embedded_can::blocking::Can` only defines `transmit()`. `receive()`, `bus_state()`, and `set_filter()` would need to be added as extension methods on a separate trait, resulting in a fragmented API. The trait hierarchy becomes: `embedded_can::blocking::Can` + `FlexCanExtensions` — this is confusing for users and provides no benefit over a single well-designed trait.

**Rejected: No `embedded-can` dependency at all:**
Maximum flexibility, but users lose automatic compatibility with the entire embedded-hal ecosystem. Every board support package, every HAL crate, every example in the embedded Rust community assumes `embedded_can::Frame` compatibility. Ignoring this is an unnecessary adoption barrier.

---

### Decision 4 — FFI Boundary and Safety Contract

**Adopted: All unsafe code confined to `flexcan-sys`; `flexcan-core` is `#![forbid(unsafe_code)]`**

**Boundary definition:**

The FFI boundary is the interface between `flexcan-core` (safe Rust) and `flexcan-sys` (unsafe Rust + C). The boundary is defined by the safe public API of `flexcan-sys`.

```
flexcan-core  (safe Rust)
      │
      │  calls safe Rust functions only
      ▼
flexcan-sys public API  (safe Rust functions, unsafe implementations)
      │
      │  contains unsafe { } blocks
      ▼
C HAL functions  (hal_spi_t, hal_gpio_t, hal_timer_t function pointers)
      │
      ▼
C controller code  (mcp2515.c)
```

**Types that cross the boundary:**
- `CanFrame` — crosses from `flexcan-core` to `flexcan-sys` as a Rust struct (no conversion needed)
- `CanBusState` — crosses from `flexcan-sys` to `flexcan-core` as a Rust enum
- `FlexcanStatus` — crosses as a Rust enum
- C HAL structs (`hal_spi_t`, `hal_gpio_t`, `hal_timer_t`) — never cross into `flexcan-core`; they are wrapped in safe newtypes inside `flexcan-sys`

**Invariants the C caller must uphold (documented per function):**
1. All `hal_*_t` function pointers must be non-null and valid for the lifetime of the `Mcp2515Controller` that holds them
2. The C HAL functions must not call back into Rust (no re-entrancy across the boundary)
3. `hal_spi_t.transfer()` must not be called concurrently — the `&mut self` in `CanController::transmit()` enforces this at the Rust layer; the C layer must not violate it independently

**Invariants `flexcan-sys` enforces before calling C:**
1. Null-check all function pointers during `Mcp2515Controller` construction — if any are null, construction fails with an error, not a panic
2. Verify the controller is initialized before any operation — uninitialized controller returns `FlexcanStatus::NotInitialized`
3. `&mut self` on all mutating trait methods — the borrow checker enforces single-threaded access at the Rust layer

**`unsafe` inventory (complete list, pre-implementation):**
| Location | Reason | Invariant making it sound |
|---|---|---|
| `flexcan-sys`: calling `hal_spi_t.tx` | C function pointer call | Non-null guaranteed at construction |
| `flexcan-sys`: calling `hal_spi_t.rx` | C function pointer call | Non-null guaranteed at construction |
| `flexcan-sys`: calling `hal_spi_t.transfer` | C function pointer call | Non-null guaranteed at construction |
| `flexcan-sys`: calling `hal_gpio_t.write` | C function pointer call | Non-null guaranteed at construction |
| `flexcan-sys`: calling `hal_gpio_t.attach_irq` | C function pointer call | Non-null guaranteed at construction |
| `flexcan-sys`: calling `hal_timer_t.delay_us` | C function pointer call | Non-null guaranteed at construction |
| `flexcan-sys`: `bindgen`-generated struct access | C struct layout assumed correct | `bindgen` verifies layout against headers at build time |

**What is NOT on the unsafe inventory:**
- All of `flexcan-core` — `#![forbid(unsafe_code)]` enforces this at compile time
- Any cross-crate function that takes `&CanFrame` — `CanFrame` is a pure Rust struct, no raw pointers

**Rejected: Allowing unsafe in `flexcan-core`:**
Makes the safety boundary a convention rather than a compiler-enforced rule. If future contributors need to add unsafe for performance reasons, the compiler will no longer warn them that they are doing something architecturally significant. `#![forbid(unsafe_code)]` is a load-bearing attribute, not stylistic preference.

---

### Decision 5 — M2a / M2b Sequencing Rationale

**Adopted: Split into M2a (architecture) and M2b (implementation), separated by FFI Contract approval**

**Why M2a before M2b:**

M2 contains two distinct types of engineering work:
1. *Design decisions* — crate structure, trait interface, `embedded-can` alignment, FFI strategy. These decisions have permanent consequences. Getting them wrong means the public API is wrong, and fixing it later is a breaking change.
2. *Implementation work* — porting `can_error`, `can_timing`, `can_frame` from C to Rust, wiring MCP2515 via FFI. This is well-defined once the design decisions are made.

Combining both into one milestone creates a risk: implementation begins before architecture decisions are resolved. When a design question arises mid-implementation, the pressure to ship drives premature closure. The split forces the hard questions to be answered with a clear head, before any code exists that would be costly to change.

**Why the FFI Contract between M2a and M2b:**

The FFI boundary is the location where unsafe code and C interact. Writing the contract *before* M2b implementation means:
- Every `unsafe` block in M2b is written against a pre-approved invariant, not invented ad-hoc
- Code review of M2b unsafe blocks has a reference document to check against
- If M2b implementation reveals that the FFI contract is incomplete, the contract is updated and re-approved before proceeding — not silently worked around

**Sequencing summary:**

```
ADR-0002 approved
       │
       ▼
M2a: Crate skeletons + embedded-can evaluation
       │
       ▼
FFI Contract document written and approved
       │
       ▼
M2b: Core logic ported, MCP2515 wired, tests passing
       │
       ▼
M3: Hardware bring-up
```

---

## Consequences

### Positive
- `#![forbid(unsafe_code)]` on `flexcan-core` is compiler-enforced — not a convention
- `CanFrame` implementing `embedded_can::Frame` gives free interoperability with the embedded-hal ecosystem
- The `CanController` trait is designed for FlexCAN's actual requirements, not constrained by `embedded_can::blocking::Can`'s narrow scope
- All unsafe code is inventoried before implementation — no surprises during code review
- M2a/M2b split forces architecture questions to be answered before implementation pressure exists

### Negative / Open Items
- Two-crate layout adds build complexity versus a single crate. `flexcan-sys` must be compiled as a mixed Rust/C target, which requires `cc` crate or `cmake` integration in `build.rs`
- The `embedded-can` dependency adds an external crate to `flexcan-core`. Version pinning and future compatibility must be managed carefully
- The blocking `CanController` trait will need an async variant in M6. The two traits (`CanController` and a future `AsyncCanController`) must be designed to be consistent — this is flagged as an M6 constraint but not resolved here
- The `unsafe` inventory above is pre-implementation. M2b may surface additional unsafe blocks not anticipated here. Each addition requires a line in the FFI contract document before the code is merged

---

## Open Questions for HQ Review

**Q1 — `embedded-can` version pin:**
The `embedded-can` crate is part of the `embedded-hal` 1.0 ecosystem. At time of writing it is at `0.4.x`. Should `flexcan-core` pin to a specific minor version or use a semver range? Pinning prevents surprise breakage; a range allows automatic patch updates. Recommendation: `embedded-can = "0.4"` (semver range for patch updates, manual bump for minor).

**Q2 — `CanFilter` type ownership:**
`CanFilter` (used in `set_filter()`) is referenced in the `CanController` trait but not defined in this ADR. It should live in `flexcan-core`. Its fields (id, mask, extended flag) are identical to those in the existing C `mcp2515_filter_t`. Should it implement any `embedded-can` trait? Currently no such trait exists in `embedded-can 0.4`. Confirm: define `CanFilter` in `flexcan-core` with no external trait implementation, revisit when/if `embedded-can` adds filter support.

**Q3 — `build.rs` strategy for `flexcan-sys`:**
Compiling the C HAL code from Rust requires either the `cc` crate (invokes the C compiler from `build.rs`) or keeping the existing CMake build as the outer build system. For M2a/M2b, CMake remains the outer build system — `cargo build` is invoked from within the CMake build. This decision has consequences for CI/CD and standalone `cargo build` usability. HQ should confirm this is acceptable for M2, with a full build system unification decision deferred to after M3.

---

## Review Checklist

- [ ] Crate structure approved (two crates: `flexcan-core` + `flexcan-sys`)
- [ ] `CanController` trait signature approved
- [ ] `embedded-can` compatibility decision approved (`CanFrame` implements `embedded_can::Frame`; `CanController` is independent)
- [ ] FFI boundary strategy approved (all unsafe in `flexcan-sys`; `#![forbid(unsafe_code)]` on `flexcan-core`)
- [ ] M2a/M2b sequencing approved
- [ ] Three open questions answered or deferred with explicit decisions

**Status:** `Draft — Pending Headquarters Review`

Do not begin M2a implementation until this ADR is approved.
