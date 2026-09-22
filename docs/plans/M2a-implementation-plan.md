# M2a — Implementation Plan
## Rust Architecture and embedded-can Evaluation

**Status:** Ready for implementation
**Prerequisite:** ADR-0002 approved ✅
**Blocks:** FFI Contract document → M2b
**Do not begin:** M2b implementation

---

## Purpose

M2a answers every significant design question about the Rust core before any
production logic is written. M2b implementation is unambiguous only after M2a
delivers its prototype findings and the ADR-0002 amendment is approved.

---

## Ordered Task List

Tasks are sequential. Do not proceed to the next task until the current one
has a clear verifiable done condition met.

---

### Task 1 — Create `flexcan-core` crate skeleton

**`flexcan-core/Cargo.toml`**
```toml
[package]
name = "flexcan-core"
version = "0.1.0"
edition = "2021"

[dependencies]
embedded-can = "0.4"

[profile.dev]
panic = "abort"

[profile.release]
panic = "abort"
```

**`flexcan-core/src/lib.rs`**
```rust
#![no_std]
#![forbid(unsafe_code)]
#![deny(warnings)]
#![deny(missing_docs)]

//! FlexCAN core middleware — hardware-independent CAN bus library.
```

**Done when:** `cargo build` and `cargo build --target thumbv7em-none-eabihf`
both pass with zero warnings.

---

### Task 2 — Create `flexcan-sys` crate skeleton

**`flexcan-sys/Cargo.toml`**
```toml
[package]
name = "flexcan-sys"
version = "0.1.0"
edition = "2021"

[dependencies]
flexcan-core = { path = "../flexcan-core" }
```

**`flexcan-sys/src/lib.rs`**
```rust
//! FlexCAN FFI layer — C HAL type definitions and unsafe wrappers.
//! All unsafe code in the FlexCAN project lives in this crate.
```

**Done when:** Both crates compile together. No circular dependency.

---

### Task 3 — Define public types in `flexcan-core`

**`types.rs` — `FlexcanStatus`**
```rust
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum FlexcanStatus {
    Ok,
    InvalidParam,
    Timeout,
    BusOff,
    NotInitialized,
    BufferFull,
    NoData,
    Hardware,
}
```

**`frame.rs` — `CanFrame`**
Define with `id: u32`, `dlc: u8`, `data: [u8; 8]`, `is_remote: bool`,
`timestamp_us: u32`. Implement `embedded_can::Frame` — this validates Q1 and
confirms `embedded-can = "0.4"` resolves cleanly. Record the exact trait bounds
required — input to Task 6.

**`error.rs` — `CanBusState`**
```rust
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum CanBusState {
    ErrorActive,
    ErrorPassive,
    BusOff,
}
```

**`filter.rs` — `CanFilter` stub**
```rust
#[derive(Debug, Clone, Copy)]
pub struct CanFilter {
    pub id:       u32,
    pub mask:     u32,
    pub extended: bool,
}
```

**Done when:** All types compile. `CanFrame` successfully implements
`embedded_can::Frame` with no errors.

---

### Task 4 — Define `CanController` trait (base only)

```rust
pub trait CanController {
    type Error: core::fmt::Debug;
    fn transmit(&mut self, frame: &CanFrame) -> Result<(), Self::Error>;
    fn receive(&mut self) -> Result<Option<CanFrame>, Self::Error>;
    fn bus_state(&self) -> CanBusState;
}
```

Do not add `set_filter()` yet — that is Task 5.

Write one mock implementation in `#[cfg(test)]` to confirm the trait is
implementable:

```rust
#[cfg(test)]
mod tests {
    use super::*;
    struct MockController;
    impl CanController for MockController {
        type Error = ();
        fn transmit(&mut self, _: &CanFrame) -> Result<(), ()> { Ok(()) }
        fn receive(&mut self) -> Result<Option<CanFrame>, ()> { Ok(None) }
        fn bus_state(&self) -> CanBusState { CanBusState::ErrorActive }
    }
    #[test]
    fn mock_controller_satisfies_trait() {
        let mut c = MockController;
        assert!(c.receive().is_ok());
    }
}
```

**Done when:** Trait compiles. Mock test passes.

---

### Task 5 — Prototype `set_filter()` in both positions

**This is a prototype exercise, not a commitment. Both variants must compile.**

**Variant A — in base trait:**
```rust
pub trait CanController {
    // ... existing methods ...
    fn set_filter(&mut self, index: u8, filter: CanFilter) -> Result<(), Self::Error>;
}
```

Implement on `MockController`. Document: what does a controller with no hardware
filters return here? How many lines does this add?

**Variant B — extension trait:**
```rust
pub trait FilterableCanController: CanController {
    fn set_filter(&mut self, index: u8, filter: CanFilter) -> Result<(), Self::Error>;
}
```

Implement on `MockController`. Document: does application code that needs filters
have to change its generic bounds? Does `<C: CanController>` vs
`<C: FilterableCanController>` feel natural at the call site?

**Done when:** Both variants compile. Written comparison exists covering:
- What STM32 bxCAN (28 filter banks) looks like under each variant
- What a zero-hardware-filter controller looks like under each variant
- Which variant produces cleaner application-layer generic bounds
- Recommended decision with reasoning

This comparison is the input to the ADR-0002 amendment.

---

### Task 6 — Investigate `embedded-can` integration options

**The form of any adapter is not decided. Neither is its achievability.
This task determines both.**

Three possible outcomes — M2a determines which is achievable:

- **Outcome A:** A blanket `impl embedded_can::blocking::Can for C where C: CanController`
  is achievable and semantically correct
- **Outcome B:** A blanket impl is not achievable; a manual adapter struct is
  provided for controllers that opt in
- **Outcome C:** No adapter is provided; the integration question is deferred
  with documented reasoning

Do not assume Outcome A is the target. Prototype all three paths far enough to
determine which is sound.

**Problem 1 — `Error` trait bound:**
`embedded_can::blocking::Can` requires `type Error: embedded_can::Error`.
`CanController::Error` is bounded only by `core::fmt::Debug`. Attempt to compile
the blanket impl and record the exact compiler error. Evaluate:
- Add `embedded_can::Error` bound to `CanController::Error` — does this break
  `MockController` with `type Error = ()`?
- Use a wrapper error type inside the adapter — is the wrapping lossless?
- Conclude Outcome A is blocked, evaluate Outcome B

**Problem 2 — `Ok(None)` receive vs blocking `receive()` semantic mismatch:**
`embedded_can::blocking::Can::receive()` must return `Self::Frame` or an error.
There is no "nothing available" return. Evaluate:
- Spin-poll until `Ok(Some(frame))` — document timing implications
- Return a specific error — is there a semantically correct variant?
- Conclude Outcome A is not achievable for non-blocking controllers

**Done when:** All three outcome paths attempted. Written finding states which
outcome M2a recommends, why, and what trade-offs it carries. No adapter code
merged until the ADR-0002 amendment is approved.

---

### Task 7 — Define `flexcan-sys` HAL types and verify C/Rust ABI

Sketch the Rust representations of `hal_spi_t`, `hal_gpio_t`, `hal_timer_t`
from `hal/hal_interface.h`:

```rust
#[repr(C)]
pub struct HalSpi {
    pub tx:          Option<unsafe extern "C" fn(*const u8, u16) -> i32>,
    pub rx:          Option<unsafe extern "C" fn(*mut u8, u16) -> i32>,
    pub transfer:    Option<unsafe extern "C" fn(*const u8, *mut u8, u16) -> i32>,
    pub cs_assert:   Option<unsafe extern "C" fn()>,
    pub cs_deassert: Option<unsafe extern "C" fn()>,
}
```

**Why a Rust-only layout test is insufficient:**
`core::mem::size_of::<HalSpi>()` checks the Rust compiler's view only. It does
not verify the C compiler's `sizeof(hal_spi_t)` agrees, and it does not check
field offsets. Rust and C can compute different layouts even with `#[repr(C)]`
if function pointer types, calling conventions, or pointer sizes differ.

**Real C/Rust ABI verification using `ctest2`:**

Add to `flexcan-sys/Cargo.toml`:
```toml
[dev-dependencies]
ctest2 = "0.4"
```

Create `flexcan-sys/tests/layout.rs`:
```rust
use ctest2::TestGenerator;

fn main() {
    let mut cfg = TestGenerator::new();
    cfg.header("hal_interface.h");
    cfg.include("../hal");
    cfg.generate("../hal/hal_interface.h", "hal_layout_tests.rs");
}
```

`ctest2` compiles a real C program against the actual header using the same
C compiler as the project, captures `sizeof(hal_spi_t)` and
`offsetof(hal_spi_t, field)` from the C compiler, and compares them against
Rust's `size_of::<HalSpi>()` and `offset_of!(HalSpi, field)`. A mismatch
fails with the exact discrepancy printed.

**If `ctest2` is unavailable, use a `build.rs` C probe:**
```rust
// build.rs
fn main() {
    let output = cc::Build::new()
        .file("src/layout_probe.c")
        .try_compile("layout_probe");
    // Capture sizeof/offsetof output, write to OUT_DIR/layout_constants.rs
    // Rust test reads constants and compares to size_of::<HalSpi>()
}
```

**Done when:** One ABI verification approach compiles and passes. Q3 decision
(bindgen vs manual) recorded based on outcome.

---

### Task 8 — Sketch `Mcp2515Controller` and validate `Send`/`Sync`

Sketch the struct fields — do not implement methods yet:

```rust
pub struct Mcp2515Controller {
    spi:   *const HalSpi,
    gpio:  *const HalGpio,
    timer: *const HalTimer,
    // internal state: AtomicBool interrupt flag, init flag, etc.
}
```

**Note on `'static` and C-owned memory — read before writing the constructor:**

A `&'static HalSpi` reference looks safe but is misleading at the C/Rust
boundary. `'static` on a Rust reference means "valid for the entire program
lifetime" — but when the pointee is C-owned memory, the compiler cannot verify
this. The `'static` annotation is a programmer assertion the compiler accepts
on faith. If the C side frees or moves the struct, the reference is silently
dangling.

Taking `*const HalSpi` in an `unsafe fn` is more honest:

```rust
impl Mcp2515Controller {
    /// # Safety
    /// `spi`, `gpio`, and `timer` must point to valid, initialized HAL structs
    /// that remain at the same memory address for the entire program lifetime.
    /// This invariant cannot be verified by the compiler for C-owned memory —
    /// the caller is solely responsible for upholding it.
    pub unsafe fn new(
        spi:   *const HalSpi,
        gpio:  *const HalGpio,
        timer: *const HalTimer,
    ) -> Result<Self, InitError> { ... }
}
```

The raw pointer signature makes the unsafe contract visible at every call site.
A `&'static T` signature hides it inside the annotation and gives callers a
false sense that the compiler has verified the lifetime.

**Validate `Send`/`Sync` — treat as unknown until evidence is collected:**

Raw pointers are neither `Send` nor `Sync` by default. Do not assume either is
implementable. Work through and document:

- What fields does the struct contain? Each raw pointer type blocks `Send`/`Sync`
  by default
- Does the C HAL guarantee the pointed-to structs are safe to access from a
  different execution context?
- Does the ISR model (ISR sets atomic, main loop polls) introduce shared mutable
  state that would make `Send` unsound?
- Is there any scenario where two contexts access the controller simultaneously?

Record one of three outcomes for `Send`:
1. Sound — write `unsafe impl Send` with a documented invariant
2. Requires a C HAL guarantee that cannot be confirmed — withhold, document why
3. Insufficient information — list exactly what is missing

Record one of two outcomes for `Sync`:
1. Sound — document the invariant (unlikely given `&mut self` on all mutating methods)
2. Not implementable without external synchronization — document why

No `unsafe impl` is written without its documented invariant present in the
same commit.

**Done when:** Struct compiles. Both `Send` and `Sync` have a recorded outcome
with explicit reasoning.

---

### Task 9 — Propose MCP2515 adapter location

Based on Tasks 7 and 8, propose where `Mcp2515Controller` lives:
- A module in `flexcan-sys` (alongside FFI types)
- A module in `flexcan-core` — conflicts with `#![forbid(unsafe_code)]`
- A future separate `mcp2515` crate

Record the proposal and reasoning. Confirmed at M5 (RP2350 port).

---

### Task 10 — Answer ADR-0002 open questions

| Question | Answer |
|---|---|
| Q1 — `embedded-can = "0.4"` version range | Confirm or specify |
| Q2 — `CanFilter` in `flexcan-core`, no external trait | Confirm |
| Q3 — `bindgen` vs manual `#[repr(C)]` | Recorded in Task 7 |
| Q4 — CMake as outer build for M2/M3 | Confirm |

---

### Task 11 — Verify compilation on host and Cortex-M4F target

```bash
cargo test -p flexcan-core
cargo test -p flexcan-sys
cargo build -p flexcan-core --target thumbv7em-none-eabihf
cargo build -p flexcan-sys --target thumbv7em-none-eabihf
cargo clippy -p flexcan-core -- -D warnings
cargo clippy -p flexcan-sys -- -D warnings
```

**Done when:** All six commands pass. Zero warnings. Zero clippy findings.

---

### Task 12 — Write ADR-0002 amendment

Records M2a findings on the three unresolved items:

1. `set_filter()` position — decision with prototype evidence from Task 5
2. `embedded-can` adapter — outcome (A, B, or C) with evidence from Task 6
3. `Send`/`Sync` — decision with safety justification from Task 8

**Location:** `docs/adr/ADR-0002a-m2a-amendment.md`

**This amendment must be reviewed and approved before M2b begins.**

---

### Task 13 — Write FFI Contract document

**Location:** `docs/architecture/ffi-contract.md`

Translates ADR-0002 Section 4 (strategic safety contract) into concrete
per-function invariants for M2b code review:

- Complete `unsafe` inventory (every block that will exist in M2b)
- Per-function: what Rust checks before calling C, what C must not do
- ISR model for MCP2515 `/INT` — concrete implementation description
- `Send`/`Sync` outcome from Task 8
- Pointer lifetime rules (no C retention of Rust-owned memory)
- Error mapping: `hal_status_t` → `HalError` variants

**This document must be approved before M2b begins.**

---

### Task 14 — Add crate structure diagram to `docs/architecture/`

Simple diagram showing:
- `flexcan-core` (safe Rust, no_std)
- `flexcan-sys` (unsafe, FFI types)
- Dependency arrow: `flexcan-sys` → `flexcan-core`
- Arrow: `flexcan-sys` → `hal_interface.h` (C)
- Arrow: `flexcan-sys` → `mcp2515.c` (C, location per Task 9)

---

## Deliverables

| Deliverable | Task | Required for |
|---|---|---|
| `flexcan-core` crate compiling on host + Cortex-M4F | 1–4, 11 | M2b |
| `flexcan-sys` crate compiling on host + Cortex-M4F | 2, 7, 11 | M2b |
| `set_filter()` position finding | 5, 12 | ADR amendment |
| `embedded-can` adapter outcome | 6, 12 | ADR amendment |
| `Send`/`Sync` finding | 8, 12 | ADR amendment |
| ADR-0002 amendment (all three resolved) | 12 | M2b gate |
| FFI Contract document | 13 | M2b gate |
| Crate structure diagram | 14 | `docs/architecture/` |

---

## Acceptance Criteria

- `cargo test` passes on host for both crates
- `cargo build --target thumbv7em-none-eabihf` passes for both crates
- `clippy` zero warnings on both crates
- `CanFrame` successfully implements `embedded_can::Frame`
- `set_filter()` decision recorded with prototype evidence
- `embedded-can` adapter outcome recorded with prototype evidence
- `Send`/`Sync` decision recorded with safety justification
- ADR-0002 amendment approved by HQ
- FFI Contract document approved by HQ

---

## Out of Scope

- Porting C logic to Rust — M2b
- MCP2515 method implementation — M2b
- Hardware bring-up — M3
- RP2350 HAL — M5
- RTOS/async integration — M6
- Formal MISRA audit — commercial milestone
