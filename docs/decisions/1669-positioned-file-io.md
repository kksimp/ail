# 1669. Use one positioned call for file reads and writes at an offset

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (`std.fs`, `std.file`), speed
- **Spec rules:** std.fs.47 (amended)

## Context

ADR 1373 moved `fs.read_range` and `fs.fd_read` to `pread`. Writes at an offset (`fs.fd_write`, `fs.write_at`) and
`fs.fd_read_into` still did `lseek` then the call, and Windows did `SetFilePointerEx` then `ReadFile` (ail#2891).

## Decision

They use `pread` and `pwrite` on Linux and macOS, and `ReadFile` and `WriteFile` with the offset in an `OVERLAPPED` on
Windows. No API changes. Whether a call at an offset moves the descriptor's position is left unspecified (it does on
Windows and does not elsewhere), so a negative `off` of `fs.fd_write` after one is defined only for `mode` 3.
`std.file` never depends on the position: a writer either always gives an offset or was made by `append`.

## Rejected alternatives

- **Keep the old position rule:** `pwrite` leaves the position alone and Windows moves it, so keeping the rule needs an
  extra seek on every write, which is the call being removed.
