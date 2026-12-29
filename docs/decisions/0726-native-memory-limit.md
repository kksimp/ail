# 0726. A memory cap for native programs, checked when the heap takes a chunk

- **Status:** Accepted
- **Date:** 2026-10-21
- **Decided by:** AI (delegated, ADR 0076; the designer delegated this batch's decisions on 2026-10-20)
- **Topic:** 20 — AI semantic API
- **Spec rules:** run.limit.2, run.limit.5, run.limit.6
- **Builds on:** [ADR 0288](0288-run-limits-timeout-memory-steps.md), [ADR 0407](0407-bump-allocator-no-header.md)

## Context

`ail run --max-memory MB` protects an agent from a program that grows
without bound (run.limit.2), but a binary from `ail build` had no cap and
could exhaust the machine.

## Decision

`rt.alloc` calls `limits_chunk` only when it maps a new chunk. The runtime
sums the bytes of earlier chunks that were used and traps, with the
interpreter's message, if that plus the request exceeds the cap
(`rt/native/limits.ail`, slots 49-51). Traps print the trap line and exit 1.
The check costs nothing on the allocation fast path. A `list.push` that grows
a list reaches it through `alloc`. The cap counts heap bytes in use, not
resident memory, so it is a little below what `ail run` measures for the same
program. When lane 171's collector replaces the bump allocator, the check
moves to its chunk request.

## Rejected alternatives

- **`setrlimit(RLIMIT_AS)`.** The kernel kills the program on a failed `mmap`
  with no message, and address space is not resident memory.
- **Read `/proc/self/status` as the interpreter does.** Linux only, and a
  read per check.

## Amendment (2026-12-29): only what the block needs, near the limit

With several threads, a thread takes a run of up to 64 pages (1 MB) at a time for its larger blocks (#2640). Where no
free run was that long, the program ended with `run.limit.2`, although the block itself, 8 pages say, had room. Four
tasks with 80 MB in use, in blocks of 128 KB, ended in every run at limits up to 105 MB and in about half at 120 MB; now
in none, down to 86 MB (`tests/limits/limit_memory_tasks.ail`).

- When a run would pass the limit, the thread takes a free run of 16 pages or more, else just the block's pages
  (`tb_large_take`).
- In a low-pause build the last collection before the trap only ended a mark that was running, and such a mark keeps
  what was let go since it began. A second collection follows then.
- What stays: the limit counts the heap up to its highest page, and blocks do not move. With blocks of many sizes a
  large one may find no hole. Four threads, blocks of up to 3 MB, 115 to 130 MB in use: about 6 of 10 runs still end
  at a limit of 200 MB, and 1 of 25 at 230 MB. A program should have a limit of about twice what it keeps.
