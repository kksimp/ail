# 1525. Keep `List[int]` at 8 bytes; narrow only where proven, and make sized lists fast

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** Kaleb (designer), 2026-12-05
- **Topic:** native code generation; list representation
- **Spec rules:** none yet (the narrowing pass gets its rules when it is built)

## Context

[OQ-145](../open-questions.md#oq-145--adaptive-element-width-for-listint-binarytrees-2026-12-05):
binarytrees keeps node indexes in `List[int]` (8 bytes each) where the C twin uses `int` (4 bytes).
Under a small simulated cache (cachegrind, 32 KiB L1, 8 MiB last level, depth 18) AIL has 2.2x C's
L1 data misses and 5x its last-level misses. Wall time, s (with ADR 1518):

| host, depth | C `int` | C `int64_t` | AIL `List[int]` | AIL `List[i32]` |
|---|---:|---:|---:|---:|
| cloud Xeon, 18 (min of 3) | 0.261 | 0.270 | 0.208 | 0.221 |
| ail-linux, 20 (min of 9) | 1.338 | 1.493 | 1.377 | 1.478 |
| M2, 20 (min of 9) | 0.851 | 0.852 | 0.611 | 0.743 |

The width costs C 0-12%; `List[i32]` was slower than `List[int]` in AIL (range checks on `to_i32()`,
and a peel the checked conversion blocked, fixed by #2360).

## Options considered

### Option A — adaptive width at run time (rejected)
Every `List[int]` starts 4 bytes wide and widens on the first value outside `i32`.
- **Pros:** tight lists with no source change.
- **Cons:** a width test on every load and store of every `List[int]`; a hidden full copy the first
  time a big value goes in; every runtime helper, slice, `par` hand-off and FFI view learns two
  layouts; a list's cost depends on its data, which breaks "what you write is what runs".

### Option B — narrow types in source, made fast (chosen)
`List[i32]` (and `u8`, `u16`, `u32`, `i8`, `i16`) already store that width. Make their loads, stores
and checked conversions at least as fast as `List[int]`'s and document them as the opt-in.

### Option C — compile-time narrowing where proven (chosen, as a prototype)
When the compiler sees a `List[int]`'s whole life (it does not escape to another module, FFI or a
`par` hand-off) and proves every stored value fits in `i32` (loop counters, lengths, constants,
small arithmetic on them), it stores the list 4 bytes wide. No run-time width test, no re-widening;
results, traps and trap messages are unchanged. `ail explain` reports which lists were narrowed.

## Decision

Kaleb, 2026-12-05, on the recommendation not to make it automatic: "okay let's do what you
suggest". On compile-time narrowing for provable cases: "sounds good let's do that".

- `int` stays 8 bytes; `List[int]` has no run-time adaptive width.
- Sized lists (`List[i32]` ...) are the documented opt-in and must be at least as fast as `List[int]`.
- Compile-time narrowing of provably small, non-escaping `List[int]`s is prototyped; how many
  benchmarks it reaches is reported before it is proposed for merge.

## Rationale

AI understanding and readability come first (ADR 1077): A makes a list's cost depend on its data
and adds a cost no program can opt out of. B keeps the width visible where the list is declared.
C changes speed only, like inlining, so nothing new needs to be learned or can go wrong.

## Consequences

- Speed work: sized-list stores (`to_i32()` checks), loops over sized lists (vectorized like
  `List[int]`'s), and the unroll budget; each gets its rule numbers when built.
- The quick reference names `List[i32]` for large index arrays once it is as fast as `List[int]`.
- The narrowing pass needs an escape analysis for lists and a range analysis for stored values.

## Rejected alternatives

- A, run-time adaptive width: a width test on every access and data-dependent copies, for a gap
  the measurements above show is 0-12% even in C.
- Changing the C twin to `int64_t`: the C twin stays what a C programmer writes (coordinator call,
  2026-12-05).
