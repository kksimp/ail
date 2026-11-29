# 1341. Descriptor handles for `std.file`

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (`std.file`, `std.fs`), speed
- **Spec rules:** std.fs.45-48, std.file.1, 2, 6, 9, 11 ([17-std.md](../spec/17-std.md))
- **Partly supersedes:** [1071](1071-streaming-file-handles.md) (its rejection of Option B)

## Context

ADR 1071 built `std.file` over `read_range` and `write_at`, so a handle held no descriptor and every fetch or flush opened and closed the file. It rejected descriptor handles because "none of it measured to matter". The I/O benchmark of ail#1663 measured it. On a Linux cloud disk the cost is small. On the Mac SSD (after the readahead hints of ADR 1331's follow-up) a `Writer` of 1 MiB parts took 1713 ms against 973 ms for `write_bytes`, and the `Reader` stayed 1.3 to 2 times slower than C: an open and a close of a written file cost about 1 ms on APFS, paid once per part.

## Options considered

### Option A: keep the open per part (ADR 1071's choice)
- **Pros:** no descriptor to leak; a handle never pins a file.
- **Cons:** the per-part open and close, measured above; the kernel sees many short-lived descriptors, so it restarts its readahead each time.

### Option B: a descriptor per handle (chosen)
`std.fs` gains four primitives, `fd_open`, `fd_read`, `fd_write` and `fd_close` (std.fs.45 to 48), lowered over the `os_*` arms the whole-file forms already use (so the three hosts share one code path and Windows goes through its `win_*` arms). `Reader` and `Writer` hold the descriptor; their `drop` closes it on every path out of the scope (`own.uniq.3`), and `close` is idempotent.
- **Pros:** one open per stream; sequential reads keep one kernel readahead stream; no new OS code, only new entry points; record/replay wrappers return the recorded bytes and never touch files.
- **Cons:** a handle keeps the file it opened when the path is removed or replaced (as every open file does); on Windows a removal of an open file can be refused; a descriptor is a resource that a program's own misuse of the primitives can leak (the handles never do).

### Option C: a runtime `File` type with its own buffer
- **Pros:** fewer AIL-level copies.
- **Cons:** a new built-in type, new lowering for every method, and a second place that must match `std.file`'s rules. The buffering the handles need is a few lines of AIL.

## Decision

Option B. The primitives are `fd_open(path, mode)` (modes 0 read, 1 create or empty, 2 write in place, 3 append), `fd_read(fd, path, off, len)`, `fd_write(fd, path, off, data)` and `fd_close(fd)`; the path is passed only to name a failure's `fs.IoError`. A `Reader` fetches 64 KiB at first and doubles up to 1 MiB while reads stay in order, reads of 256 KiB or more go straight to the file, and a `Writer` writes parts of 64 KiB or more directly.

Behaviour changes, all in `std.file`:
- A handle keeps the file it opened (std.file.1, std.file.11). Before, a reader saw whatever the path held at each fetch, so a replaced file was read from the new one.
- `Reader.read` after `close` fails with `fs.IoError` (a bad descriptor); before, it still read the path.
- The misuse traps of `read`, `read_exact`, `seek` (reader and writer) are plain `unreachable` messages with the rule ID, not `requires` contracts. A `requires` on a method of a `unique` handle made the compiler drop the caller's handle at the end of the next executed `if` block (a lowering fault that remains open in the compiler); the message no longer prints the whole struct, which was huge.

## Measurements

Linux x86-64 cloud container, 400 MB file, median of 5 cold runs, `tools/perfbench/io/run.sh 400`: `Reader` at 1 MiB parts 168 ms (C 167), at 64 KiB 176 (C 226), at 4 MiB 137 (C 152); `read_bytes` 234 (C 272); `Writer` of 1 MiB parts 551 ms (`write_bytes` 952, C 408). The Mac SSD, ARM64 and Windows were not run from here.

## Rationale

AI understanding first (ADR 1065): the handle's rules read the same, with fewer special cases ("no file is held" is replaced by the ordinary open-file rule); no ambiguity added. Speed is then the decider: the per-part open is the measured cost, and the fix is local. Token usage is unchanged (the `std.file` surface is the same).

## Consequences

- `std.fs` has four more experimental-by-use primitives; a program should use `std.file`, which owns the lifecycle.
- Hosts: new entry points in `check/stdlib.ail`, `check/effects.ail`, `lower_os.ail`, `lower_record.ail`, `rt/native/fsfd.ail`, `rt/native/record.ail`. No syntax change; native-only (ADR 0865).
- `--record` records `fd_open` (the descriptor), `fd_read` (the bytes) and `fd_write`; a replay never opens a file.

## Rejected alternatives

Options A and C above. Also: a `pread`-only reader with a descriptor per call (the open is the cost); keeping `requires` on the handle methods (the lowering fault above).
