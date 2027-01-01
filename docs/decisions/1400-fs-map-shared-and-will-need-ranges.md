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

## Amendment (2026-12-23): `fs.map_all`

- **Decided by:** AI (delegated, ADR 0076). **Criterion:** speed and memory; the language gets no new type.

`fs.map_all(paths)` maps several files into one `bytes`, each from the next multiple of 65536. Language models over
a host's file-size limit come in parts (`NAME-00001-of-00005.gguf`), and a reader that takes offsets into one `bytes`
had to copy them into one file first, a second copy of tens of gigabytes on the disk. The files are mapped with
`MAP_FIXED` over one reserved block, so the view is laid out as `fs.map`'s and `fs.unmap`, `fs.will_need` and
`fs.drop` work on it unchanged.

- **65536 on every system**, not each system's page: the offsets a program computes are then the same everywhere.
- **Windows copies for now.** Its views start on 65536-byte boundaries and nothing can be placed between the last page
  of one and the next boundary, so a read there would fault. A view needs the gap filled another way first.

Rejected: a list of views (`List[bytes]`): every kernel that takes a `bytes` and an offset would need to know which
view an offset is in. A rope type over several views: a second `bytes` layout (ADR 1016 rejects it).

## Amendment (2027-01-01): `fs.map_all` maps shared on macOS

- **Decided by:** AI (delegated, ADR 0076). **Criterion:** speed; nothing a program prints changes.

macOS drops a large file that is mapped with `MAP_PRIVATE` from its file cache once the GPU has read it, and keeps one mapped
with `MAP_SHARED` (kksimp/Ail-LLM pull request 830: 8 to 21% against 90 to 100% of a 3.4 GB model left), so a model in several
parts was read from the disk again at each start. The parts are now mapped shared there. Linux keeps `MAP_PRIVATE`.
