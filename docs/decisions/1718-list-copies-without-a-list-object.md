# 1718. Native: a list copied into an in-place field is copied without a list object

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture; 25 — Optimization strategy
- **Spec rules:** [native.sroa.4](../spec/23-native.md). No new syntax
- **Builds on:** [0923](0923-struct-scalar-replacement.md) (scalar replacement), [1450](1450-escape-analysis-stages.md)
  (measure what stays on the heap first), the in-place list fields of mem.layout.7

## Context

The question was whether objects that never leave a function can be kept off the heap. Two earlier
attempts stopped: frame-allocated list literals grew frames, and the conservative stack scan then kept
dead objects alive (ADR 1558, parked); freeing dead strings at scope end pays only with a large live heap
(ADR 1579). ADR 1450 counted allocation sites statically and found that the counts did not predict the gain.

So this time the allocations were counted at run time, per site, with a verdict on whether the object can
leave its function (a debug build of the compiler; the patch and tables are in the project library under
`beat-c-plan/results/local-objects/`). Of the allocations made directly by the program's own code:

| program | allocations | cannot leave their function | of which: list copies only taken apart |
|---|---:|---:|---:|
| the compiler building itself | 1.25 G | 38% | 12.4% |
| the compiler checking itself | 297 M | 2.3% | 0.2% |
| Garlic loading a saved article | 1.59 M | 42% | 17.1% |
| 18 perfbench programs | | struct and enum objects: about 0 | 0 |

The benchmarks have nothing left: `sroa.ail` and `stack.ail` took their objects, and their strings are
ADR 1579's. In the two real programs one shape stands out. Storing a list into a struct field that keeps
its list in place (mem.layout.7) lowers to `rt.list_copy` (or `rt.list_copy_deep`), three loads of the
copy's header words into the field, and a store of 0 over the copy's elements word (#2831). The copy's
32-byte list object is dead three loads after it is made. The generated `copy.T` functions do this for
every list field of every struct they copy.

## Decision

`compiler/mir/listhead.ail` (native.sroa.4), after the other allocation passes. A call of `rt.list_copy` or
`rt.list_copy_deep` whose every use is a load of header word +0, +8 or +16, or the store of 0 at +16 that
ends it, all in the block of the call, with the elements word read at least once and not after that store,
becomes:

1. a load of the source's length, before the call;
2. a call of `rt.list_copy_data` or `rt.list_copy_deep_data` (`compiler/rt/native/list_head.ail`), which
   makes only the element block: the same kind, room and bytes `list_copy` gives it, the shared empty
   block for an empty source;
3. the loads of +0 and +8 replaced by that length (a copy's room is its length), the load of +16 by the
   block, the store of 0 removed.

Nothing goes in the frame, and the collector is unchanged. Between the call and the store into the field
the block is held by a register or a spill slot alone. The collector scans a list's element block whole
when a pointer other than a list's reaches it first (`gc_mark_loop`: "queued whole"), so every element is
found; under the low-pause collector a block made during a mark is born marked and the store into the
field keeps its barrier, as before. The stale-word hazard of #2831 (a dead list object that marks the block
for an old length) is gone where the pass applies, because there is no list object.

`AIL_OPT_OFF=listhead` turns the pass off.

## Measurements (cloud x86-64, main 26bf1fb1; wall time needs the real hosts)

| | pass off | pass on | change |
|---|---:|---:|---:|
| Garlic page load, instructions (callgrind, one thread, goal 32 MB, growth 100) | 4,301.9 M | 4,229.4 M | -1.7% |
| of which `gc_mark_loop` | 374.6 M | 349.7 M | -6.7% |
| of which `alloc_raw` + `list_alloc` + `gc_sweep_range` | 330.6 M | 303.5 M | -8.2% |
| compiler compiles Garlic, instructions (callgrind, same settings) | 192.00 G | 184.19 G | -4.1% |
| of which `gc_mark_loop` | 58.38 G | 55.87 G | -4.3% |
| of which `alloc_raw` + `list_alloc` + `gc_sweep_range` | 28.20 G | 24.98 G | -11.4% |
| compiler builds itself, one thread, wall (4 runs each) | 101 to 129 s | 100 to 114 s | inside the noise |
| compiler builds itself, peak resident memory (4 runs each) | 1,798 to 1,912 MB | 1,835 to 1,869 MB | none |
| compiler checks itself, one thread, wall (median of 6) | 14.69 s | 14.67 s | none |

The compiler built with the pass and the one built without it write byte-identical executables. Cloud wall
time varies by 13% between runs of one binary, so the instruction counts are the result here; the real
hosts' wall times are owed (`beat-c-plan/jobs/listhead-ab.sh` in the project library). Peak memory does not
move: the objects removed are dead at once, and the peak is set by what is live.

## Consequences

- One runtime root more (`rt.list_copy_deep_data`, which reaches `rt.list_copy_data`).
- The census shows what is left, largest first, for later decisions (none taken here):
  results of the program's own functions that the caller only takes apart or reads (23% of the compiler
  build's allocations, 16% of its check's, 21% of Garlic's), of which lists unpacked into an in-place field
  are 4%, 11% and 12%; local work lists of no fixed size and lists lent to calls (18% of the compiler
  build's, 13% of Garlic's); and list copies that are only read (5% of the compiler build's). The first
  needs the callee to build the list in the field, or a list result in the caller's frame; the second is
  ADR 1579's freeing extended to lists; the third is leaving the copy out when the source can't change.

## Rejected alternatives

- **Keeping the list object in the frame** (`salloc` of three words): what ADR 1558 did for list literals.
  It grows frames, and its cost was dead objects kept alive by stale frame words. Not needed here: the
  three words are plain values.
- **Returning the three words from the runtime in registers:** needs a multi-value call form in MIR and both
  code generators. Two of the three words are the source's length, which the caller can read itself.
- **A runtime call that writes the field's three words itself:** the store of the elements word would skip
  the low-pause build's store barrier, or the runtime would have to repeat it. Leaving the stores in the
  generated code keeps both collectors on the path they already have.
- **Widening scalar replacement to every local list** (work lists, lists lent to calls): they grow, so they
  have no fixed set of values; that is frame allocation again (ADR 1558) or explicit freeing (ADR 1579).
- **Committing the run-time census as a build mode:** it adds a second runtime root and a counter call per
  site for a tool used once per investigation. Kept as a patch in the project library.
