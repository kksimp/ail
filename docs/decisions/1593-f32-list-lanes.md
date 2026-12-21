# 1593. Loops over `List[f32]` in lanes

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

When every `fadd`, `fsub`, `fmul` and `fdiv` of the body is read only by its `f32_round`, and each operand is a
lane or a value that holds an `f32` number (type `f32`, an `f32_round`, or an `fconst` that is one), the lanes stay
singles (`vmap_ps`): a lane's 8 bytes hold two singles, so `vldx`/`vstx` `imm` 3 move eight singles (`vmovups`
ymm) or four (`vmovups` xmm, `ldr q`/`str q`), the operations are `vaddps`/`vmulps`/... on ymm and xmm and
`fadd v.4s`/... on ARM64 (`imm` 3), splats narrow the double first (`vcvtsd2ss` + `vbroadcastss`, `fcvt s` +
`dup v.4s`), and the rounding disappears. A pass does eight or four elements, and such a loop peels nothing for
alignment (as the 32-bit lanes of native.vec.13): one unaligned 32-byte access costs less than up to seven scalar
iterations, each a conversion to a double and back. The double result of
two singles' `+ - *` is exact, and their quotient is rounded to 53 bits, finely enough that rounding it to 24 bits
gives the correctly rounded single quotient (53 >= 2 * 24 + 2), so the single operation has the scalar loop's bits.
`AIL_OPT_OFF=vps` keeps the lanes doubles.

## Rejected alternatives

- **Single lanes only, no double lanes:** a body with an operation not read by a rounding (a compare, a `float`
  result) or an operand that is not an `f32` number would have no exact single form; those keep double lanes.
- **Four singles a pass (xmm) in single lanes** (the first form, 2026-12-13): the state updates of recurrent
  models (gated delta net, Mamba-2) are bound by the arithmetic once the state is singles, and the scalar
  alignment peel was a fifth to a third of such a loop. Eight a pass was taken on 2026-12-18 (see Consequences).
- **Eight elements a pass (two ymm of doubles):** more registers for the same conversions; four is what the
  `float` loops do.

## Consequences

The #2644 column loop on cloud x86-64: 28 ms in single lanes, 54 ms in double lanes (scalar singles 172 ms, the
old 8-byte layout 118 ms, `float` 21 ms). A Mamba-2 130M-sized state (4.7M numbers) stepped in four parts: 1.2 ms
a token against 2.5 ms for `float` at four threads, 2.1-2.9 ms against 5.9-6.3 ms at one.
Eight singles a pass (2026-12-18), prompts of 400 tokens at four threads on cloud x86-64 with `ail-llm --act 8`
(f32 recurrent states): Granite 4.0 H 350M 220 -> 252 tok/s, Falcon-H1 0.5B 144 -> 167, Qwen3.5 0.8B 133 -> 140;
the gated-delta-net step went from 11% to 6% of the prompt, same output.
Tests: `tests/native/run/list_f32_lanes.ail` (every length 0 to 40, offsets, a comprehension, a division; output
is the scalar loop's on x86-64 and ARM64) and `tests/native/run/list_f32_ps.ail` (single lanes with a quotient, a
difference, constants and fixed operands; the same bits as the scalar and the double-lane loops, x86-64 and ARM64).

## Amendment (2026-12-20, provisional): `List[float]` beside `List[f32]`

Decided by: AI (delegated, ADR 0076). A loop over `List[f32]` elements may also read and write `List[float]`
elements: a snake row (`std.audio.30`, singles in, the per-channel parameters in doubles, singles out) and the
vocoder and VAE activations of kksimp/ail#2846 all mix the two, and stayed scalar. Such a loop keeps double lanes (no
single-precision lanes): a double is loaded and stored as it is, at twice the singles' byte index (one `add` a
pass), so every element still has the scalar loop's bits. Cloud x86-64, one core: `Snake.apply` and a conv's snake
keys 5.3-5.8 -> 1.85 ns a value. Tests: `tests/native/run/vmap_f32_mixed.ail` (snake row, widen, narrow and a
read-modify-write of a `List[float]`, lengths 1 to 103 at an offset, x86-64 and ARM64 under emulation) and
`tests/native/run/audio_snake_lanes.ail`.

Rejected: widening the row into a `List[float]` first in std (that copy is itself a mixed loop, so it is scalar), and
single-precision lanes for mixed loops (a double operand can't be held in a single).
