# 1576. `os.memory()`: the machine's physical memory

- **Status:** Accepted
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for by ail-llm
- **Topic:** 17 — Standard library
- **Spec rules:** [std.os.8](../spec/17-std.md)
- **Relates to:** [ADR 1213](1213-proc-run-options.md) (`os.hostname`)

## Context

A program that sizes a cache or a copy by the memory it has (ail-llm widens a model's experts at load only while the
copy fits) had no way to ask. It guessed a fixed size (4 GiB in ail-llm), too little on a 64 GB machine and too much on
an 8 GB one, or read `/proc/meminfo`, which only Linux has.

## Decision

`os.memory() int` (std.os.8) is the physical memory in bytes as the system reports it, 0 when it gives none: Linux
`sysinfo` (`totalram * mem_unit`), macOS `sysctlbyname("hw.memsize")`, Windows `GlobalMemoryStatusEx`
(`ullTotalPhys`). It needs the `env` capability, as `os.hostname` does: both are facts of the machine. The runtime is
`rt.os_memory` in compiler/rt/native/os_memory.ail.

## Consequences

- `tests/native/run/os_memory.ail` checks it is more than 64 MiB and stable; it matches `MemTotal` of `/proc/meminfo` on
  Linux x86-64 and under qemu ARM64. The macOS and Windows arms build but were not run from the lane.
- A container's or job object's limit is not applied: the number is the machine's. A limit is another question (cgroup
  `memory.max`), left until a program asks.

## Rejected alternatives

- **Available rather than total memory.** It moves while the program runs and with the page cache; a program sizing a
  copy can take a fraction of the total, and the total is the same on every call.
- **`/proc/meminfo` in each program.** Linux only, and text to parse.
