# 1558. Native: list literals that stay in one function live in the frame

- **Status:** Proposed (parked 2026-12-10: slows the compiler self-check and Garlic, see the end)
- **Date:** 2026-12-10
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture; 25 — Optimization strategy
- **Spec rules:** [native.stack.6](../spec/23-native.md)
- **Issue:** #1974 (ask 3)
- **Builds on:** [ADR 0923](0923-struct-scalar-replacement.md) (`native.stack.1`, frame objects), [ADR 1450](1450-escape-analysis-stages.md) (stage 2: small lists next)

## Context

ADR 1450 found that the allocation cost left after struct scalar replacement and frame structs is lists:
a list is two heap blocks, a header and an element block, so `xs := [i, 2]` read and dropped costs two
`alloc_raw` calls, about 120 instructions. The issue's loop (1M such literals) runs 181 M instructions,
122 M of them in `alloc_raw`.

## Decision

1. **A pass, `compiler/mir/stack_lists.ail`,** runs after `scalar_lists` (one call in `inline.ail`). An
   `rt.list_new` or `rt.list_news` call of a constant capacity becomes two `salloc`s (header and elements),
   their header words and the three header slots the runtime writes (`len` 0, `cap`, `data`).
2. **It qualifies** when every use of the list and of its `copy`s is `get`, `set` (as the list), `len`,
   `cap`, a header `load` or `store`, `wbar`, or a push the compiler knows has room (`imm` 1: a literal's
   own pushes); and every use of its element address (`data`, or a load of the header slot at +16) is an
   element load or store. A return, a jump argument, a stored list, a runtime or user call, or a push that
   may need room keeps it on the heap.
3. **Lists that may grow stay on the heap.** A grown element block reached from a frame header is found
   by the conservative stack scan and scanned whole, past `len`, where a heap header bounds the scan
   (`gc_mark_list_data`). Letting growable lists into the frame made `tests/stress/gc_churn` mark 30%
   more (`gc_mark_in` +122 K, `gc_scan_in` +52 K instructions, the program +0.06%), so it was dropped.
4. **The budget is `native.stack.1`'s** 24 frame words per function, less what its objects took. ADR 1450
   measured that a larger frame keeps stale pointers alive. A two-element literal takes 7 words.
5. `AIL_OPT_OFF=stacklists` turns the pass off.

## Measured (cloud x86-64, callgrind instructions, same compiler with the pass off and on)

| program | pass off | pass on | change |
|---|---:|---:|---:|
| the issue's loop (1M `xs := [i, 2]`) | 180,975,300 | 28,192,687 | -84.4% |
| `tests/native/run/stack_lists.ail` | 37,108,983 | 16,408,245 | -55.8% |
| `tests/stress/gc_churn` | 250,872,998 | 250,872,998 | 0 (no list qualifies once growth is excluded) |
| `tests/stress/gc_refcell`, `conc_gc` | | | no list qualifies; the counts move by up to 14% between runs of one binary (threads) |
| `ail check compiler/main.ail` (one thread, no address randomisation, two runs each, equal) | 74,553,125,519 | 73,875,766,979 | -0.91% (`gc_mark_in` -2.0%, `alloc_raw` -0.25%) |

`ail check compiler/check/call.ail` no longer checks on its own (it reports unknown modules), so the
whole compiler is the self-check here. With address randomisation on, two runs of one compiler binary
differed by 7% (collection timing), so the self-check rows are from `setarch -R`.

ARM64: `tests/native/run/stack_lists.ail` built for aarch64-linux gives the same output under qemu.

## Rejected alternatives

- **Frame lists that grow into the heap:** correct (the runtime's `list_grow` copies out and leaves the
  header in the frame) but slower on `gc_churn`, see decision 3. A frame list could get a heap header
  when it first grows; that is a runtime change for little: a literal that is then pushed onto is rare
  in the profiles.
- **Lending lists to user calls that only read them** (as `native.stack.1` does for structs): needs list
  parameter summaries; left for a measured follow-up.
- **A separate, larger frame budget for lists:** ADR 1450's +15.6% on the compiler self-check.

## Parked (2026-12-10)

Measured at the branch head (lists made in loops of non-recursive functions, frame words set up on entry),
callgrind, `setarch -R`, `AIL_GC_GOAL_MB=32 AIL_GC_GROWTH=100`, repeatable to the instruction:

| program | pass off | pass on | change |
|---|---:|---:|---:|
| the issue's loop | 180,982,643 | 22,192,568 | -87.7% |
| `ail check compiler/main.ail` | 154,876,411,280 | 157,921,421,013 | +2.0% (`gc_mark_in` +2.0%, `alloc_raw` -0.4%) |
| Garlic, frozen Wikipedia page | 4,283,930,069 | 4,298,350,157 | +0.34% (`gc_mark_in` +2.7%, `alloc_raw` -0.6%) |

Real programs allocate a little less and mark more: a bigger frame gives the conservative stack scan more stale
words, the effect this ADR's predecessor (1450) measured for the struct frame budget. Clearing the frame list's own
words on entry did not help, so the stale words are the frame's other slots. The pass needs the collector to read
only the live slots of each frame (precise or live-slot stack maps) first.
