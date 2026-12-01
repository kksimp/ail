# 1400. `fs.map_shared` and `fs.will_need_ranges`

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asks of kksimp/ail#1645 (the rest of its list landed in ADR 1331)
- **Topic:** 17 — Standard library
- **Spec rules:** std.fs.56 (new)
- **Relates to:** [ADR 1331](1331-f16-stores-and-map-hints.md), [ADR 1305](1305-experimental-std-modules.md)

## Context

ADR 1331 gave a mapped view `will_need`, `drop`, `lock`, `unlock` and `unmap`. Two asks of #1645 were left: a hint
for a list of ranges, and a shared mapping that other processes can write and map ("caches as evictable, shared file
pages instead of heap").

## Decision

- `fs.will_need_ranges(view, ranges)`: pairs (offset, length) in a flat `List[int]`, each as `fs.will_need`, in list
  order. A flat list needs no new type and reads in the order the program will touch the data.
- `fs.map_shared(path, len)`: `fs.map` with `MAP_SHARED`. The file must hold `len` bytes (kind `other` otherwise,
  because a view past the end faults). Writes go through the existing `fs.write_at`; the page cache is coherent on
  Linux and macOS, so a mapping sees them. Growing is: extend with `write_at`, map again, `unmap` the old view;
  no copy. Native only, recorded like `fs.map` for replay (`rec_fs_map_shared`). Windows maps the file's own pages read-only, which already shows later writes (checked on ail-win, #1951).

## Rejected alternatives

- **A writable `bytes`.** `bytes` is immutable in every other place; a mutable view needs a second type, aliasing
  rules and a story for bounds when the file shrinks. Writing with `write_at` keeps one rule: the program never
  stores through a view.
- **`mremap` to grow a view in place.** Linux only; two maps of the same pages cost nothing and act the same on macOS.
- **Unmap when unreachable.** The collector does not track mappings; `fs.unmap` (std.fs.44) stays explicit.

## Not done

Nothing measured on macOS (the cloud container is Linux). `MAP_SHARED` and `write_at` coherence on macOS is the
documented behaviour of its unified buffer cache; a Mac check is queued through the coordinator.
