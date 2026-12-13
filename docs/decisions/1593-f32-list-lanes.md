# 1593. Loops over `List[f32]` in lanes of doubles

- **Status:** Accepted
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, ADR 0076), requested through the coordinator (issue #2644, part B); the number is
  provisional until the integrator assigns one
- **Topic:** 23 — Compiler architecture
- **Spec rules:** native.vec.14 (provisional)

## Context

[ADR 1592](1592-list-f32-four-bytes.md) stores a `List[f32]` as singles. A scalar `f32` loop then converts on every
load and store as well as after every operation, and native.vec.4 and .5 took only 8-byte elements, so `f32` loops
stayed scalar: the column loop of #2644 ran 172 ms against 22 ms for `float`.

## Decision

The vector loops of native.vec.4/.5 also take a one-block body whose accesses are all `List[f32]` elements. A lane
is a double: `vldx` and `vstx` with `imm` 2 load singles widened (`vcvtps2pd` from memory on x86-64, `ldr d` +
`fcvtl` per half on ARM64) and store doubles narrowed (`vcvtpd2ps`, `fcvtn`), the counters stepping in 4-byte
units, and the rounding after each `f32` operation (`f32_round`) is `vround` with `imm` 2 (`vcvtpd2ps` +
`vcvtps2pd`, `fcvtn` + `fcvtl`). A pass does four or two elements, as for `float`; stores are aligned to 16
bytes by the same peeling. Each lane does the scalar operations in the written order with the same roundings,
so every element has the scalar loop's bits. `AIL_OPT_OFF=vsingle` keeps such loops scalar.

## Rejected alternatives

- **Single-precision lanes (`vmulps`, eight a ymm):** one rounding of the single operation equals the double
  operation then rounding only for `+ - * /` with both operands singles, which holds, but it needs `f32` values in
  single registers throughout the backend (part C of #2644). Doubles reuse every existing lane operation.
- **Eight elements a pass (two ymm of doubles):** more registers for the same conversions; four is what the
  `float` loops do.

## Consequences

The #2644 column loop: 54 ms on cloud x86-64 (scalar singles 172 ms, the old 8-byte layout 118 ms, `float` 22 ms).
Tests: `tests/native/run/list_f32_lanes.ail` (every length 0 to 40, offsets, a comprehension, a division; output
is the scalar loop's on x86-64 and ARM64).
