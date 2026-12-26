# 1787. Workers are C-library threads in a Linux program that binds a C library

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 14 — FFI; 11 — Concurrency; 22 — Runtime
- **Spec rules:** [ffi.load.4](../spec/14-ffi.md)
- **Amends:** [ADR 0599](0599-native-threads-and-task-pool.md) (point 1), [ADR 0870](0870-native-extern-c-bound-lazily-with-dlopen.md) (point 4)

## Context

On Linux a worker is a raw `clone` thread (ADR 0599). It has no thread state of the C library, so
inside a C function it uses the main thread's: one `errno`, one allocator cache, one loader lock
owner. ADR 0870 listed the result as a limit ("the first call must be from the main thread") and
nothing enforced it. A plain loop of C calls that the compiler spreads over cores breaks it with no
task in the source, and the fault is wider than the first call: a C function that calls `malloc`
from two workers at once corrupts the allocator. Measured on Linux x86-64 with four cores: a loop of
2,000,000 calls of a pure C function ended wrong in 33 of 40 runs, and a loop of calls that
`malloc` and `free` in 40 of 40, also when the main thread made the first call. The standard
library binds Vulkan and CUDA the same way.

## Decision

1. **A program that binds a C library and has tasks starts its Linux workers with
   `pthread_create`**, on the same stacks (`pthread_attr_setstack` over the worker's slot of the
   stack region, above the same guard page), as macOS always did. Each worker then has its own
   C-library state. The program is the one whose lowered runtime has `rt.ffi_dlopen`: it is already
   a dynamic executable that needs glibc 2.34, where `pthread_create` is in `libc.so.6` as `dlopen`
   is. The lowering gives `rt.start_thread` and `rt.stack_top` the bodies of
   `compiler/rt/native/ffi_thread.ail` (`compiler/mir/lower_ffi_thread.ail`).
2. **Every other program is lowered as before**: static, `clone` threads, the same machine code.
3. **A first call binds under a lock.** `rt.ffi_addr` reads the function's cell as before; an
   unbound cell goes to `rt.ffi_addr_first`, which holds the cell table's lock for the lookup. The
   wait yields and parks for a collection, since the holder may allocate. The cell table is made
   with a compare-and-swap. This part is for every system.
4. **The collector's helper threads stay `clone` threads.** They run the collector only, never a
   C function.
5. `ffi.load.4` states what a program may rely on. ADR 0870's limit on the first call is gone.

## Rejected alternatives

- **One lock round every C call:** correct, but it makes C calls from tasks take turns and costs
  every call two atomic operations.
- **Keep loops with C calls on one core:** stops the common crash and leaves tasks that call C
  broken; it also takes the cores from loops whose C function is thread-safe.
- **Bind every function at start, on the main thread:** against `ffi.load.1` (a missing library
  traps at the first call), and it does nothing for `malloc` in the C function.
- **Give `clone` threads a thread state by hand** (`CLONE_SETTLS` with a block laid out as glibc
  expects): the layout is glibc's private matter and changes between versions.
- **`pthread_create` in every program:** a program with no C library is static and has no C
  library to ask (ADR 0387).

## Consequences

- `tools/ffi-abi/threads.ail` (suite `ffi_abi`): four threads meet in the first call of each of
  eight functions; a worker's per-thread cell is not the main thread's; four tasks and a spread
  loop use the allocator. Five runs. Before the change it failed 20 of 20 runs.
- A later call is not slower: 200,000,000 calls took 1.00 to 1.02 s after and 1.10 to 1.12 s
  before (the cell test is now small enough to be inlined). Start time and peak memory of a
  program with four tasks and one C function are the same (2.3 ms, 14.7 MB).
- macOS and Windows workers were already threads of the system's library; they gain the bind lock.
- A stack trace, the collector's scan, the stack check and a trapped task's restart use the same
  stack slots as before; a restart starts below the C library's record at the top of the stack.
