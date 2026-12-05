# 1507. Windows `send_file` through `TransmitFile`

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2247; not syntax
- **Topic:** 17 — Standard library; native backend (PE imports)
- **Spec rules:** [std.net.96](../spec/17-std.md) (amended)
- **Amends:** [ADR 1530](1530-conn-send-file.md)

## Context

`Conn.send_file` (ADR 1530) uses the kernel's `sendfile` on Linux and macOS. On Windows it copied the file
through the program in 64 KiB parts, because the zero-copy call, `TransmitFile`, is exported by mswsock.dll and the
PE writer (`compiler/obj/pe.ail`) imported nothing from it. Static file serving on Windows paid a read and a write
per part.

## Decision

- `pe_dll_of` maps `TransmitFile` to `MSWSOCK.dll`, and `PE_DLLS` lists it. A program that never calls
  `send_file` imports nothing from it.
- On a plain TCP connection on Windows, `send_file` calls `TransmitFile(socket, file, n, 0, &ov, NULL, 0)` in
  parts of at most 1 GiB. The runtime's sockets are non-blocking, so the call is overlapped: `ov.Offset` is the file
  position (the descriptor's own position is not used or moved), and the wait on its event is bounded by the
  connection's timeout. On a timeout the send is cancelled (`CancelIoEx`) and fails with kind `timed_out`, as
  `write` does. `WSAGetOverlappedResult` gives the bytes sent; 0 means the file ended.
- A handle `TransmitFile` refuses (`ERROR_INVALID_PARAMETER`, `WSAEOPNOTSUPP`, `ERROR_INVALID_FUNCTION`) falls
  back to the copy, as `EINVAL` does on Linux. TLS connections keep the copy, since they must encrypt.

## Rejected alternatives

- **Blocking `TransmitFile` without an OVERLAPPED.** It would need the socket switched to blocking mode for the call,
  lose the connection's timeout, and start at the file's current position, which `send_file` must not move.
- **`TransmitPackets`.** Its only gain is sending headers and file parts in one call; it is reached through
  `WSAIoctl` rather than an export, and Allium writes headers with a separate `write`.
- **Loading mswsock.dll with `LoadLibrary` at run time.** The import table already serves every other DLL, and a
  static import fails at load time rather than at the first send.
