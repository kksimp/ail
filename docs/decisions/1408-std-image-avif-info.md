# 1408. `std.image.avif`: AVIF container info, no pixel decoder yet

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 — Standard library
- **Spec rules:** [std.avif.1-5](../spec/std-avif.md)

## Context

Issue #1759 asks for AVIF (and later JPEG XL) decode. An AVIF decoder is an AV1 intra-frame decoder (default CDF tables,
the arithmetic decoder, partitioning, all intra modes, palette, CfL, intra block copy, the transform set from 4 to 64
points, loop filter, CDEF, loop restoration, film grain) plus the HEIF container and the alpha plane. That is several
thousand lines and many days of verified work; JPEG XL is larger. It does not fit one lane slice.

## Decision

Land the part that is small and useful now: `avif.is_avif` and `avif.info` (size, bit depth, chroma, alpha, animated), read
from the container. A browser can tell what a file is and size its box, and the decoder has its container half ready. Checked
against Pillow (libavif) and ffprobe on files written by libavif. 10 and 12-bit files are read by the same code (the `av1C`
bits) but no 10-bit fixture exists here, since Pillow writes 8-bit only.

The decoder stays open as #1759. A reasonable order: AV1 sequence header and OBU parse, entropy decoder and CDFs, intra
frames of 4:2:0 and 4:4:4 at 8 bit with all prediction modes, transforms, post-filters, 10-bit, alpha and grids. Each step
can be verified against libavif through Pillow.

## Rejected alternatives

- **A decode stub that always fails:** a function that cannot succeed is misleading; `info` is honest about what exists.
- **Skipping the module until the decoder exists:** the container half is useful alone and is needed by the decoder.
