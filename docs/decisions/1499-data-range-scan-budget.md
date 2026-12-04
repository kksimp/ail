# 1499. A data-range scan reads no more elements than its loop nest has passes

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 23 Native code generation
- **Spec rules:** [native.bce.12](../spec/23-native.md)
- **Amends:** [ADR 0941](0941-data-range-loop-guards.md)

## Context

native.bce.12 scans a list's elements once before the outermost loop that leaves the list unchanged, so a nest's
overflow checks can go. The scan costs one pass over the whole list. With [ADR 1483](1483-field-lists-before-guards.md)
a list field of `self` is defined before the loops like a parameter, so the scan moved to the entry of small
per-block functions. std.image.av1dec's `Dec.predict_cfl` sums a 2 x 2 luma window for each pixel of a 4 x 4 to
32 x 32 block, over `self.cur`, the whole frame (6 M elements at 1080p). Every call scanned the frame: a 1080p
AVIF decode went from 0.58 s to 97 s, with 99% of it in `rt.datarange_absmax`.

## Decision

The scan gets a budget: the nest's passes, as the product of the trip counts of the counted loops from the
enclosing loop in to the nest's own loop whose start and bound are known before the enclosing loop (a loop whose
count is not known there counts once). `rt.datarange_absmax_upto(xs, depth, budget)` returns the cap, without
reading the list, when the list (or its rows together) holds more elements than the budget, so the guard fails and
the nest runs with its checks. `rt.datarange_work` forms the product and saturates. The same budget applies to the
scan of loop interchange (native.bce.13). A scan therefore never costs more element reads than the nest it serves
has passes.

Measured in the cloud container (x86-64 Linux):

| Program | Before | After |
|---|---:|---:|
| 1920 x 1080 AVIF decode (`avif.decode`, chroma from luma) | 65.6 s | 0.56 s |
| `tests/cases/std_avif_decode.ail`, instructions | 2,022 M | 735 M |

The matrix nests of `bce_data_range` (n x n lists under n^3 passes) still scan and lose their checks.

## Rejected alternatives

- Not scanning lists that come from outside the function (parameters, fields): `mul(a, b, n)` over parameter
  matrices is the case native.bce.12 was made for.
- A fixed element cap: a small nest called often still pays a scan per call, and a large nest over a larger list
  loses the guard for no reason.
- Caching a scan per list: a list may change between calls, and lists carry no version to test.
