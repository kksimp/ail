# 1345. `Reader.read_into`: reading into a caller-owned list

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (`std.file`, `std.fs`), speed
- **Spec rules:** std.fs.49, std.file.12 ([17-std.md](../spec/17-std.md))
- **Extends:** [1341](1341-descriptor-file-handles.md)

## Context

`Reader.read(n)` returns a fresh `bytes` each time. A loop over a large file therefore moves through new memory on every read, where the C loop it is compared with reuses one buffer. On the Mac SSD (868 MB, warm) a 4 MiB read loop took 111 ms against 57 ms for C with about no page faults and 6 to 10 MiB resident, so the cost is cache misses from rotating through fresh buffers, not the kernel (ail#1663). A `bytes` value is immutable, so the buffer cannot be reused by changing `read`.

## Decision

`Reader.read_into(buf, n)` reads into a caller-owned `List[u8]`, whose contents it replaces, and returns the count. The list keeps its capacity across calls. The primitive under it is `fs.fd_read_into(fd, path, off, buf, n)` (std.fs.49), wired like `fd_read` (checker, effects, lowering, record and replay). Both are experimental in 0.3. `read` is unchanged. A read under 262144 bytes is served through `read`, so the internal buffer and the position stay as they are for mixed use; a larger one goes straight from the descriptor into the list. No syntax change.

## Rejected alternatives

- **A mutable `bytes` buffer type:** a new type and new lowering; `List[u8]` already is the program's byte buffer (`push_u8`, `bytes.from_list`).
- **Making `read` reuse its result:** `bytes` is immutable and may be kept by the caller.
- **`Writer.write_from(buf)`:** no measured gap; a write already takes the caller's `bytes` without a copy.
- **Reading into a `bytes` window of the heap:** needs unsafe access and breaks the value rule.
