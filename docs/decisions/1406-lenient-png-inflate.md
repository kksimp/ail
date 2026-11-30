# 1406. Lenient PNG and DEFLATE decoding (`png.decode_lenient`, `compress.inflate_lenient`, `compress.unzlib_lenient`)

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 — Standard library
- **Spec rules:** std.compress.18, std.png.15


## Context

Issue #1863: real-web PNGs with a wrong chunk CRC-32 or zlib Adler-32, or bytes after the zlib stream, decode in every
browser but fail in `png.decode`, and `compress.inflate` refuses trailing bytes (std.compress.2). Garlic repairs the file
itself first.

## Decision

Add opt-in lenient functions and leave the strict ones alone: `compress.inflate_lenient` and `compress.unzlib_lenient`
(built in, sharing the strict inflater; they stop at the final block and ignore the rest) and `png.decode_lenient`
(ignores chunk CRCs, the Adler-32 and trailing bytes). Defects that change what the image is still fail.

## Rejected alternatives

- **Lenient by default:** contradicts std.compress.2 and std.png.10, whose strictness is tested and relied on by tools that
  validate files (ADR 1250). Browser behaviour is wanted by clients, not by every caller.
- **An options struct or flag on `decode`:** a second signature per codec for one bit; a separate name reads at the call.
- **Repairing in AIL before calling the strict functions:** needs a full parse of the DEFLATE stream to find where it ends,
  which is what the inflater already does.
