# 1561. Native: no young generation on the non-moving collector

- **Status:** Accepted
- **Date:** 2026-12-10
- **Decided by:** AI (delegated, ADR 0076): the coordinator, under Kaleb's 2026-11-30 delegation of non-syntax design calls, on the measurements of a prototype
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none
- **Issue:** kksimp/ail#1974 ask 4

## Context

On a Garlic page load, allocation and collection take a large share of the
instructions; marking (`gc_mark_in`, `gc_scan_in`, `gc_drain_in`) is about 10%.
The collector is conservative, non-moving mark-sweep (ADR 0563) with lazy and
parallel sweeps (ADR 1540, 1529) and a heap goal that grows with the live data.
#1974 asked whether minor collections would cut the marking of a growing heap.
Objects cannot move, so the fitting design is sticky mark bits: a minor
collection marks only blocks allocated since the last collection plus those
reachable from written old blocks. A prototype was built and measured
(callgrind, cloud x86-64, main 5a3bf52f); it was never merged.

## Options considered

### Option A — keep the single-generation collector (chosen)
- **Pros:** no barrier on pointer stores; no second invariant for every runtime change.
- **Cons:** a growing heap is marked in full at each collection (few, since the goal grows with it).

### Option B — sticky-mark-bit young generation with a card barrier
- **Pros:** marking per minor collection falls to the survivors (about half the marking on the programs measured); smaller heaps from more frequent collections.
- **Cons:** slower everywhere measured; a barrier on every pointer insertion; unsound in the prototype after four rounds of fixes.

## What the prototype measured

Prototype: a sweep that keeps marks, a minor sweep that reads only pages that
may hold young or free blocks, a card byte per 512 bytes of the heap region,
an 8-instruction barrier in compiled code at the `wbar` sites of ADR 1541 plus
every pointer `push`, cards in the runtime's store helpers, and a check that
traces the whole heap after each minor mark.

| | main | barriers only | minor collections on |
|---|---:|---:|---:|
| numeric perfbench (9 programs) | | +0.00 to +0.06% | same |
| `ail check compiler/check/call.ail` (GC excluded) | 934.9M | +1.6% | unsound (see below) |
| regex_scan | 2,743.8M | +2.2% | +4.3% |
| tests/stress gc_churn | 250.5M | +7.9% | +9.5% |
| DOM-like tree build, heap 61 to 429 MB | 6,125.9M | +2.0% | +2.9% (128 MB nursery), +12.4% (32 MB) |
| 125 MB old tree, 3M short-lived lists (the best case) | 5,086.4M | +0.8% | +6.4% |

Marking did fall (best case: `gc_mark_in` 435M to 201M), but every minor
collection sweeps each page that holds a young or free block, since free blocks
are threaded through pages that also hold old ones (sweep 254M to 523M), and
scanning dirty cards cost more than the marking saved (470M). The barrier costs
about as much as the `push` it guards (compiled code +13% on the tree build).

## Missed barriers

ADR 1541's barrier guards stores that overwrite a pointer (snapshot at the
beginning). A generational barrier must guard stores that insert one into an
old object. The whole-heap check found these classes missing:

1. `push` into an old list, inline and in `rt.list_push`: the slot never held a pointer.
2. The map's key caches and new entries (`map_find`, `map_probe`, `map_append`).
3. `list_insert`, `list_extend` and the runtime sites guarded by `store_wb_on()` alone.
4. Fills after an allocation (`list_alloc`: header, then the data block, whose
   allocation may collect and promote the header, then the store). Only a coarse
   fix exists: dirty the cards of every block the stack points at after each collection.
5. After those fixes the compiler still fails the check (an old list's data
   block holding an unmarked element), likely MIR stores whose value is typed
   `Int` but carries a pointer.

A missed barrier frees a live object.

## Decision

The collector stays single-generation. No write barrier is added to programs
that do not choose the low-pause collector.

## Rationale

It slowed every program measured, the best case included, and it costs the
runtime cost users can't opt out of (ADR 0076, ADR 1077 speed order). Making it
sound needs an insertion barrier at every pointer store of the runtime and the
compiler, a second invariant every later change must keep. Escape analysis,
stack lists, a cheaper allocation path and a cheaper mark per pointer attack the
same share with no barrier (#1974 asks 1 to 3).

## Consequences

- #1974 continues with the allocation fast path, frame lists and mark cost.
- Revisiting needs a redesign first: a minor sweep proportional to young data
  (per-page free lists kept across minor collections, or line marking), an
  insertion barrier audited against every pointer store (the whole-heap check
  as a gate suite), a barrier that skips young targets cheaply, and a fix for
  fills after an allocation that does not rescan large blocks.
- The prototype stays on branch `claude/project-thread-n262k8` (commit 9a92039b), unmerged; its
  numbers are in `/mnt/project-files/1974-2509/young-gen.md`.

## Rejected alternatives

- **Sticky-mark-bit young generation (option B):** slower on every program measured (tree build +2.9% at a 128 MB nursery and +12.4% at 32 MB, best case +6.4%, gc_churn +9.5%; the barrier alone +1.6% on `ail check` and +7.9% on gc_churn) and unsound without an audit of every pointer store.
- **OS dirty-page tracking in place of a barrier (soft-dirty bits, write watch, `mprotect`):** no barrier cost, but Linux soft-dirty is not built into every kernel (not in the cloud host's), macOS needs a fault handler per first write, and the sweep cost above remains.
- **A copying nursery:** objects cannot move under conservative stack roots (ADR 0563).
