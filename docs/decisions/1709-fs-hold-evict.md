# 1709. `fs.hold` and `fs.evict`: which pages of a view stay in memory

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 17 — Standard library; files
- **Spec rules:** `std.fs.59` ([17-std.md](../spec/17-std.md))

## Context

ail-llm (kksimp/Ail-LLM) maps a model's file and reads all of it, in the same order, for every token. When the file is
larger than free memory the system takes the pages unused for longest, which are the next ones needed, so every token
read the whole file from the disk. Holding the layers that fit and reading only the others is several times faster, but
`fs.lock` and `fs.drop` (ADR 1331) do not get there:

- `fs.lock` is refused past the limit on locked memory, which is 8 MB for most Linux accounts.
- `fs.drop` takes pages from the program and leaves them in the system's file cache. Linux marks a page dropped after use
  as used, and after a second round as active: the pages the program had asked for ahead (`fs.will_need`), not used yet,
  were the ones to go. They were read twice and still missing when needed.

## Decision

- **`fs.hold(view, at, n) ! IoError`** locks the range, and where that is refused makes the pages the program's own: the
  mapping is private, so a page written to is copied in place. Linux does it for a range in one call
  (`MADV_POPULATE_WRITE`), elsewhere one word of each page has 0 added to it. The range is writable only during the call.
- **`fs.evict(view, at, n)`** releases the lock, asks Linux to put the pages out of its cache (`MADV_PAGEOUT`), and then
  does what `fs.drop` does, which also frees a copy `hold` made.

ail-llm on 4 cloud x86-64 cores under a memory limit, tokens a second written, the same tokens each time:

| Model, limit | the system alone | `fs.lock` and `fs.drop` | `fs.hold` and `fs.evict` |
|---|---:|---:|---:|
| 8B, 4.9 GB, in 4 GB | 0.13 | 0.71 | 0.94 |
| the same, locked memory limited to 8 MB | 0.13 | 0.19 | 0.97 |
| 2B, 1.7 GB, in 1.5 GB, after a text of 1,335 tokens | 0.57 | 0.37 | 1.08 |

The columns are from different builds of ail-llm on the same day, whose margins differ too, so they show the size of the
effect and not more. A disk's speed sets all of them (about 0.7 GB/s there).

## Rejected alternatives

- **`fs.lock` falling back by itself.** Its contract is a lock, which fails where it is refused; a caller may count on
  the pages being the file's own.
- **`fs.drop` with `MADV_PAGEOUT`.** Programs use it on files they will read again soon, ail-llm for one while it
  loads: the next start would find the file gone from the cache.
- **`posix_fadvise(POSIX_FADV_DONTNEED)`.** It takes a file, not a view, and skips pages that are mapped.
- **Reading parts into `bytes` of their own.** A program then has two places a tensor can lie in, for every read of it.
