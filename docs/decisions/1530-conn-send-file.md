# 1530. `Conn.send_file`: zero-copy file sends on a connection

- **Status:** Accepted; amended by [ADR 1507](1507-windows-transmitfile.md) (Windows uses `TransmitFile`)
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.96](../spec/17-std.md)

## Context

A static file server written on `std.net` had one way to send a file: read it into a `bytes` value and `write_bytes`
it. Every byte then crosses into the program and back out, and a large file costs its whole size in memory for the
length of the send. nginx, H2O and Caddy send static files with `sendfile(2)`, which copies from the page cache to
the socket inside the kernel. The Allium web server (its v1 spec, section 5.4) needs the same to meet its
static-file benchmarks.

## Decision

`c.send_file(fd int, offset int, count int) int ! NetError` on a `net.Conn` (`std.net.96`):

1. **It takes a descriptor, not a path.** `fd` comes from `fs.fd_open(path, 0)` (`std.fs.45`). A server opens a
   file once and serves many requests and byte ranges from it; a path form would pay an open and a close per send,
   and `std.file` already owns opening files.
2. **It returns the count sent**, which is `count` unless the file ends first. A short count is not an error: a file
   that shrank between `fs.metadata` and the send is the caller's to notice, as with `read`.
3. **Linux and macOS plain TCP use `sendfile`**: Linux `sendfile(out, in, &offset, count)`, macOS
   `sendfile(fd, s, offset, &len, NULL, 0)`. The socket is non-blocking, so a short send waits for the socket to be
   writable with the connection's timeout, exactly as `write` does. If the kernel refuses the file (`EINVAL`,
   `ENOSYS`, `EOPNOTSUPP`: a pipe or special file), the rest is copied.
4. **TLS connections and Windows copy** in 64 KiB parts through the same write path as `write_bytes`. TLS must
   encrypt in user space (there is no kernel TLS here). Windows' `TransmitFile` lives in `mswsock.dll`, which the
   PE writer does not import yet; that is a compiler change, filed separately, and the copy keeps the behaviour
   the same meanwhile.

## Rejected alternatives

- **`send_file(path)`**: an open and close per call, and no way to keep a hot file open across requests.
- **`send_file` taking a `file.Reader`**: `std.file` handles are `unique` and buffered; a send at an offset would
  have to ignore the buffer and position, which reads as a bug. A descriptor says exactly what is used.
- **Leaving it to `fs.map` plus `write_bytes`**: mapping avoids the read copy but still copies into the socket
  buffer from user space, and maps the whole file per request.
- **`splice` on Linux**: needs a pipe pair per connection; `sendfile` from a regular file is the same copy with
  fewer calls.

## Consequences

- A plain HTTP/1.1 static file response costs one `write` for the head and a few `sendfile` calls for the body.
- TLS responses are no faster than `write_bytes` yet; kernel TLS offload would be a later runtime decision.
- Not recorded by `--record` (it runs as an unrecorded call, which a replay stops at).
