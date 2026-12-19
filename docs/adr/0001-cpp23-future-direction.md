# ADR 0001: C++23 as the future direction

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements them. The earlier record (Go with
  the `walk` toolkit) is kept unchanged and still governs production.

## Context

OpenAlive is written in Go. The released v1.3.0 uses a 6.74 MB executable and
about 19 MB of private memory in the tray ([baseline](../baseline.md)). Much of
that is expected to come from the language runtime and the UI toolkit. The
project wants a smaller and lighter application without losing features.

v1.4.0 is incomplete and unreleased, so it cannot serve as a reference.

## Decision

1. **C++23 is the future technology direction.**
2. **Go remains the production implementation.**
3. **The migration happens on an independent branch**, `feat/cpp23`.
4. **The Go implementation is not removed.**
5. **The transition requires proven functional parity with v1.3.0**, checked
   against the [feature matrix](../FEATURE_MATRIX.md).
6. **Graphics decisions depend on measured prototypes.** Native controls with
   custom styling, GDI and dark mode are evaluated first. Direct2D/DirectWrite is
   adopted only if a prototype shows a visual gain worth its cost.
7. **Distribution stays both portable and installable.**
8. **Earlier records about v1.4.0 stay as history**, but are not migration
   requirements.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Stay on Go only | Keeps the runtime and toolkit cost that motivates the change |
| Migrate from v1.4.0 | Incomplete and unreleased: there is no stable reference |
| Replace Go at once | Leaves no working product while parity is unproven |

## Consequences

- Two implementations exist during the migration. Go receives any urgent fix.
- The C++ build reproduces v1.3.0, defects included, until each
  [pending decision](../GO_AUDIT.md#6-pending-decisions) is approved.
- Windows with MSVC becomes necessary to build; Go was cross-compiled from Linux.
- If the prototype misses the memory goal, the work stops for review.
- Moving production to C++ needs a new ADR.

## Affected components

`cmd/openalive` and everything under `internal/`, plus the installer and release
script. The internal design is in the
[architecture proposal](../ARCHITECTURE_PROPOSAL.md), which stays *Proposed*
until the prototype validates it. The steps are in the
[migration plan](../MIGRATION.md).
