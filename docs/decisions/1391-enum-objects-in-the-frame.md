# 1391. Enum values that are only matched or lent live in the frame

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** [native.stack.5](../spec/23-native.md)
- **Builds on:** [ADR 0923](0923-struct-scalar-replacement.md) (and its stack allocation, native.stack.1), [ADR 0392](0392-native-structs-and-methods.md)

## Context

An enum variant with a payload is a heap object (header, tag, payload).
Issue #1810 measured the Garlic script engine: its value type is an enum with
scalar payloads, and every result of arithmetic allocates, so allocation and
collection are 33 to 49% of its instructions. A two-word unboxed form (tag
and payload in registers) would change the representation of every enum in
lists, fields, parameters and the runtime: too wide for one change, and it
was not needed for the pattern that was measured.

## Decision

The stack allocation of ADR 0923 (native.stack.1) takes enum objects too. An
allocation of an enum variant qualifies under the rules a struct does: every
use is a slot `load` or `store`, or an argument for a parameter the callee
only reads. A parameter of an enum type is borrowed under the same
summaries. Everything else (a return, a store of the object, a comparison of
two objects by identity, a runtime call) keeps the heap object. The header
word written into the frame carries the enum's kind. `AIL_OPT_OFF=stackenum`
turns it off.

## Measured (x86-64, cloud container)

A loop of 30 million `V.Num(float)` values that are matched and passed to a
reader: 0.454 s before, 0.073 s after. The output is identical with
`AIL_OPT_OFF=stackenum` (test `stack_enum`).

## Rejected alternatives

- **An unboxed two-word enum.** Changes the ABI of every enum; the frame
  allocation gets the measured win for values that do not leave.
- **Scalar replacement of enum objects.** A `match` loads each variant's
  slots in its arms, including slots a given value never stored, so the
  "each slot read is stored once" condition of ADR 0923 fails; the frame
  object has no such condition.
