# ADR 0024: the C++ build is the product

- **Status:** Accepted
- **Date:** 2026-12-21
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md), which made C++23 the future direction and
  left the moment of the change open.

## Context

The C++ build has every feature of v1.3.0 and the interface 2.0.0
([ADR 0023](0023-interface-2-0-0.md)). v1.4.0, in Go, is incomplete and was never
released.

## Decision

1. The next version is 2.0.0, in C++. There will be no new versions in Go.
2. v1.3.0 stays the reference for the behavior, as before.
3. The features of v1.4.0 are still not requirements. Each one needs its own approval.
4. The Go code, its branches and its releases stay as they are.

## Consequences

- Phase 5, the installer and the portable zip, is the next step
  ([ADR 0026](0026-installer.md)).
- This does not publish 2.0.0. The release needs its own approval, after the review of
  phase 6.

## Affected components

None in the code.
