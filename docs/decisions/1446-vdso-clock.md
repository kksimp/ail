# 1446. The Linux clocks call the vDSO

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076), non-syntax calls delegated by the designer through the coordinator
- **Topic:** 21 — Standard library
- **Rules:** no new rule; `std.time.1` and `std.time.3` results are unchanged. No new syntax
- **Issue:** #2000
- **Extends:** [1444](1444-clock-and-sleep-cost.md)

## Context

After ADR 1444 a `time.mono_ns()` call on Linux costs one raw `clock_gettime` system call (about 100 ns). The
kernel maps the vDSO into every process, and its `clock_gettime` reads the clock from user space in about 20 ns.

## Decision

On Linux (x86-64 and ARM64) `clock_get(id, ts)` calls the vDSO's `clock_gettime` through `ffi_ccall`, the
C-call kernel the code generators already provide for struct calls (ADR 1074). No new backend primitive.
Each thread finds the symbol once: the image address is `AT_SYSINFO_EHDR` in the auxiliary vector (after the
environment's end); the program headers give the load bias and the dynamic section; the symbol table is
taken to end where the string table begins; the name is `__vdso_clock_gettime` (x86-64) or
`__kernel_clock_gettime` (ARM64). The address and the call frame live in the thread's scratch area.

Fallbacks, each leaving the system call in use: no auxiliary entry, a malformed image, a missing symbol, a
non-zero result, and a first answer that differs from the system call's by more than a second. macOS keeps
`clock_gettime_nsec_np` and Windows the performance counter, which are already user-space calls.

## Rejected alternatives

- A new `call_ptr` primitive: `ffi_ccall` already does exactly this on both architectures.
- Parsing the hash table to size the symbol table: DT_HASH is absent from newer kernels' vDSO; the string table
  that follows the symbol table gives the same bound with no format dependence, and a wrong bound only loses
  the speed.
- `vdso` data-page reads in AIL (no call): the page layout changes between kernels.

## Consequences

1M `mono_ns` calls: 145 to 48 ns each (627 before ADR 1444). `time.now_ms` uses the same call. The ARM64 Linux path shares the
verified kernel with macOS FFI calls but was not run on ARM64 Linux hardware here.
