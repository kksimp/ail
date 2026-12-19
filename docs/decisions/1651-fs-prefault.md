# 1651. `fs.prefault(view, at, n)`: page in a range of a view now

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 17 — Standard library; files
- **Spec rules:** `std.fs.58` ([17-std.md](../spec/17-std.md))

## Context

`fs.will_need` (`std.fs.42`, ADR 1331) asks the system to read a range of a view and returns at once; the system
may read it late or not at all. ail-llm (kksimp/Ail-LLM) loads a mixture model (OLMoE 1B-7B, 4.2 GB) as a view:
its first prompt touches experts at random, and a page that is not mapped costs a fault inside the prompt.
From a dropped page cache on 4 cloud cores the first prompt ran at 35 tok/s against 117-158 warm. ail-llm's
fix (`gguf_touch` in src/llm/gguf_model.ail, PRs 429 and 433) reads one byte of every page at load, in
16 MiB parallel tasks, capped by free memory. Every program that maps a large file at random wants this, and
Linux has a primitive for it that a loop in a program can't reach.

## Decision

`fs.prefault(view bytes, at int, n int) int` (`std.fs.58`, experimental) pages in the range before it returns and
answers the bytes the range covers. Linux: `madvise(MADV_POPULATE_READ)` over the pages (one call; the kernel
reads ahead). Where that fails (kernels before 5.14), macOS and Windows: one byte of each page in order. The range
is clipped as in `std.fs.42`. The caller chooses `n`, so a program caps it at the memory it can spare (ail-llm:
three quarters of `MemAvailable`).

Cloud x86 (4.2 GB OLMoE file on local disk): 71 ms when the file is in the page cache, about 8 s from a dropped
cache (disk-bound, about 0.5 GB/s on that box).

## Rejected alternatives

- **A flag on `will_need`.** It has no result and the spec says it never waits; a waiting call is a different
  contract.
- **A parallel touch in the runtime** (ail-llm's form). The kernel's populate path already reads ahead and maps
  in one call; a pool inside a `fs` call would be the first std call to start tasks behind the program's back.
- **A cap parameter.** The range already bounds it; the memory a program can spare is its own choice.
