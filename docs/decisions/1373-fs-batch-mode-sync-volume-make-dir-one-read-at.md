# 1373. std.fs for archivers: `Entry.mode`, `fs.sync_volume`, `fs.make_dir_one`, `Reader.read_at`, `pread`, and a 16 KiB-aligned `fs.map`

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (`std.fs`, `std.file`), speed
- **Spec rules:** std.fs.50, std.fs.51, std.fs.52, std.file.13 ([17-std.md](../spec/17-std.md)); amends std.fs.23
- **Issues:** ail#1770, ail#1772, ail#1775, ail#1763

## Context

Clove's I/O lane measured per-file costs that `std.fs` forces on an archiver: a second stat for each file's mode after `fs.scan` has stat'ed it; a full device flush per file when a restore must put many files on disk before one commit point; a `mkdir` of every path component for each directory the extractor creates; and `open`, `fstat`, `lseek`, `read`, `close` for each `fs.read_range`. A fifth item is a bug: `tests/native/run/fs_will_need.ail` failed on aarch64-linux under qemu-user with an empty view.

## Decision

- `Entry` of `fs.scan` gets `mode int` (std.fs.50), read from the stat the scan already makes: `statx` on Linux, `ATTR_CMN_ACCESSMASK` in the `getattrlistbulk` request on macOS, the same value `fs.mode` gives on Windows. A link has its own bits (the scan does not follow links; `fs.mode` does). The recorder writes ten fields per entry.
- `fs.sync_volume(path)` (std.fs.51): `syncfs` on a descriptor on `path` (Linux); `sync` then `F_FULLFSYNC` (macOS). Windows has no volume flush without administrator rights, so it fails with kind `other` and `fs.sync` per file remains the way there. Experimental.
- `fs.make_dir_one(path)` (std.fs.52): one `mkdir`; `not_found` for a missing parent, `exists` for a taken path. Experimental.
- `Reader.read_at(off, n)` (std.file.13): a positioned read on the descriptor the reader already holds, leaving the position and the buffer alone. The recommended way to read many ranges of one archive (one open instead of five calls per range). Experimental.
- `fs.read_range` and `fs.fd_read` use `pread` (Linux, macOS) instead of `lseek` and `read`: one call fewer per range, no file position moved. Windows keeps seek then read.
- `fs.map` on ARM64 Linux places the view on a 16384-byte boundary inside a block with 16384 bytes to spare. The page hints (`will_need`, `drop`, `lock`) round to 16384 there; the system hands out only page-aligned blocks (4096 under qemu-user or a 4 KiB kernel), so a hint on the first page reached the head block that holds the view's length and `MADV_DONTNEED` zeroed it. The cause was our alignment assumption, not qemu, so the test stays in the qemu pass.

## Rejected alternatives

- **`fs.sync_all(paths)`:** the issue's second idea. One call per volume is what the commit point needs, and the OS gives no way to overlap per-file flushes from user code here.
- **A `make_dir` flag instead of `make_dir_one`:** a bool argument is a second behaviour behind one name; a failure that depends on a flag is harder for a reader and a checker to see.
- **Windows `sync_volume` through a volume handle:** needs administrator rights, which a program that restores files does not have; a quiet per-file fallback would hide that the cost did not change.
- **Skipping the qemu case:** it was a real bug that real 4 KiB-page ARM64 Linux hits too.
