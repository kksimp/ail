# TBD. Scaled JPEG decode: `jpeg.decode_scaled`

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 — Standard library
- **Spec rules:** std.jpeg.TBD
- **Number:** the integrator assigns it; rename this file and the links when it does.

## Context

Issue #1878: a browser drawing a 6016x1384 srcset JPEG at a small size had to decode it in full and downscale (about 1 s,
1 GB peak). libjpeg's `scale_num/scale_denom` scales the IDCT instead.

## Decision

`jpeg.decode_scaled(data, denom)` with `denom` 1, 2, 4 or 8, a separate function so `decode` keeps its one meaning. It ports
libjpeg-turbo's reduced IDCTs (4x4, 2x2, 1x1), the per-component DCT size choice and the upsampler rules, so the output is
byte for byte libjpeg-turbo's. Checked against Pillow's `draft` (libjpeg-turbo) on 259 file and scale pairs: baseline and
progressive, gray, 4:4:4, 4:2:2 and 4:2:0, odd sizes; all equal. On a 6016x1384 4:2:0 picture the decode takes 270, 97, 50
and 37 ms at 1/1, 1/2, 1/4 and 1/8 on the cloud container.

## Rejected alternatives

- **Averaging the full-size output:** needs the full decode, which is the cost to avoid, and is not libjpeg's result.
- **Scales other than 1/2, 1/4, 1/8:** libjpeg-turbo's 9/8 to 16/8 and 3/8 to 7/8 are not asked for; adding them later is
  additive.
- **A field on `decode`:** a second signature for one number; a separate name reads at the call.
