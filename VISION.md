# FlexCAN — Vision

> Read this before reading anything else.

---

## Why FlexCAN Exists

CAN bus is one of the most widely used communication protocols in embedded systems — automotive, industrial automation, robotics, aerospace. Yet writing reliable, portable CAN firmware is harder than it should be.

The typical pattern looks like this: a developer writes CAN code tightly coupled to a specific MCU's HAL library. It works on that chip. Six months later, the hardware changes — a supply chain issue, a cost reduction, a customer requirement. The CAN code has to be partially or entirely rewritten because it never had clean boundaries in the first place.

FlexCAN was started to break that pattern.

The premise is simple: **the logic of CAN communication — frame structure, error confinement, bit timing math — has nothing to do with which chip you're running on.** A CAN frame is a CAN frame. The ISO 11898 error state machine works the same way whether the controller is an MCP2515 driven over SPI, an STM32 bxCAN peripheral, or anything else. That logic should be written once, tested once, and portable by design — not by accident.

---

## The Problem We're Solving

Embedded CAN implementations fail in predictable ways:

**Hardware coupling.** Driver code calls vendor HAL functions directly. Moving to a new MCU means rewriting the driver.

**Application leakage.** Protocol-specific concepts (sensor IDs, payload formats, application state machines) accumulate inside what should be a transport layer. The "CAN driver" ends up knowing too much about what runs on top of it.

**Untestable cores.** Because the core logic is entangled with hardware, it can only be tested on real silicon. Bugs live longer because the feedback loop is slow.

**No clear contract.** There is no defined boundary between "what this library provides" and "what the application builds on top." Users don't know what they're allowed to depend on.

FlexCAN addresses each of these directly.

---

## Who FlexCAN Is For

**Embedded engineers** who need a reliable, hardware-independent CAN communication layer and want to spend their time building the application, not re-solving the same transport problems.

**Students and engineers learning embedded systems** who want to study a well-structured, documented middleware library — one where the architectural decisions are explained, not just implicit.

**Researchers and hobbyists** building systems on multiple MCU platforms who want the same CAN code to work across all of them without modification.

**Anyone building a system where hardware might change.** If the MCU is locked in forever, tight coupling is survivable. If it might change — and it usually might — a clean boundary is worth the investment.

---

## What FlexCAN Is

FlexCAN is a **CAN bus middleware library**.

It is the layer between physical CAN hardware and whatever protocol or application is built on top of it. It provides:

- A **portable CAN frame type** — the same struct on every platform
- A **hardware abstraction layer** — so controllers are swappable without touching application code
- An **error state machine** — correct ISO 11898 error confinement behavior
- **Bit timing math** — validated, pre-computed configurations for common platform/baud combinations
- A **unified controller interface** — so application code never calls chip-specific functions directly
- **Host-buildable tests** — so the core logic is verified without hardware

---

## What Makes FlexCAN Different

**It treats portability as a first-class constraint, not an afterthought.** The core compiles on Linux with `gcc -std=c11`. No MCU. No vendor SDK. No platform headers. This is not a nice-to-have — it is a hard architectural rule.

**It separates middleware from application.** Sensor drivers, fusion algorithms, and application-layer protocol logic are explicitly excluded. They belong in applications, and the architecture physically prevents them from leaking into the library.

**It is honest about scope.** FlexCAN is not a CANopen stack. It is not a sensor fusion framework. It does not try to be everything. The `ARCHITECTURE.md` document includes a section titled "What FlexCAN Will Never Be" — and that section is taken seriously.

**Every decision is documented.** The architecture is written down. The reasons behind each decision are recorded in Architecture Decision Records. Future contributors — human or AI — start from documented intent, not archaeology.

---

## What FlexCAN Will Never Become

**It will never be an application.** FlexCAN is a library. Applications are built on top of it. The `examples/` directory shows how — it is not the project itself.

**It will never contain sensor drivers.** No IMU, temperature sensor, or actuator driver belongs here. There is no argument that makes a sensor driver a middleware concern.

**It will never require dynamic memory allocation.** Real-time embedded systems cannot tolerate unpredictable allocation. If a feature requires `malloc`, it is designed wrong for this library.

**It will never require an RTOS.** RTOS integration is an optional, additive layer. The core library works fully in a bare-metal polling environment and always will.

**It will never be vendor-locked.** No MCU vendor SDK may be a required dependency of the core library. Vendor code is confined to `hal/<platform>/` implementations that can be swapped without touching a single line of core code.

**It will never grow by accident.** Scope decisions are made deliberately, documented, and reviewed. Features are not added because they are convenient or adjacent. They are added because they are right for the library's purpose.

---

## How This Project Is Built

FlexCAN is developed using a structured milestone workflow:

- A **Project HQ** holds the long-term architecture, roadmap, and major design decisions
- Each feature is implemented in a **dedicated milestone conversation** with a self-contained brief
- Every important decision produces an **Architecture Decision Record** in `docs/adr/`
- The **repository is the source of truth** — not conversations, not memory, not assumptions

This approach means the architecture can survive team changes, session limits, and long gaps between work sessions. The documentation is the project.

---

*FlexCAN started as a student portfolio project. It is being built with the same engineering discipline that production embedded middleware deserves — because the habits formed on a student project become the habits carried into production systems.*
