# 1599. `exp` of an `f32`, in single-precision lanes

- **Status:** Accepted
- **Date:** 2026-12-18
- **Decided by:** AI (delegated, ADR 0076), requested through the coordinator (Ail-LLM's 8-bit activation mode); the
  number is provisional until the integrator assigns one
- **Topic:** 23 — Compiler architecture
- **Spec rules:** type.num.20 (provisional), native.vec.14

## Context

Ail-LLM's 8-bit activation mode has llama.cpp's precision, which computes SiLU in single precision. Its SiLU loops ran
`float` `exp` (fdlibm, with a division) on four doubles a pass: on a Mamba-2 hybrid they were 7% of a prompt. `f32` had no
`exp`; std.gpu.26's `decode.exp32` (Cephes' `expf`, defined bit for bit for the GPU kernels) was a function inlined into
the loop that built a list for `2^k` on every call (about 100 ns), and a loop over `List[float]` with `f32` arithmetic ran
in double lanes with a rounding after each operation.

## Decision

1. `x.exp()` of an `f32` is `exp32` of std.gpu.26 (type.num.20): the runtime function `rt.f32_exp` does its operations
   in order, each rounded to `f32`, and builds `2^k` from bits. `decode.exp32(x)` is now `x.exp()`. Checked equal to the
   old `exp32` on 17,111,424 inputs spread over all 2^32 bit patterns.
2. In single-precision lanes (native.vec.14) `rt.f32_exp` is the same operations on every lane (vecexp32.ail): the
   branches are compares and selects, `floor` is `vroundps`/`frintm .4s`, `2^k` is the bits of `fx + 1.5 * 2^23`
   less those of `1.5 * 2^23 - 127`, shifted left 23 in 32-bit lanes. No lane leaves the pass. New lane forms:
   `vfcmp` `imm` 16 + predicate, `vround` `imm` 4, `vshl` `imm` 64 + n, on x86-64 and ARM64.
3. A loop over `List[float]` whose loads are each read only by `to_f32()` and whose stores are of `f32` numbers runs in
   single-precision lanes too (`vldx`/`vstx` `imm` 4): eight doubles narrowed to singles a load (`vcvtpd2ps` twice and
   `vinsertf128`; `fcvtn`/`fcvtn2` on ARM64), widened back on the store. The narrowing is the rounding `to_f32()` does
   and the widening is exact, so each element keeps the scalar loop's bits. `AIL_OPT_OFF=vwideps` keeps double lanes.

SiLU of 8,192 numbers (`x / (1 + exp(-x)) * u`): `float` 2.9 ns a number, `f32` over `List[float]` 1.36 ns (x86-64).

## Rejected alternatives

- **A correctly rounded `f32` `exp` (the `float` one rounded):** two divisions and twice the operations a lane, the
  cost this removes; Ail-LLM's 8-bit mode needs llama.cpp's precision, not correct rounding, and `exp32` is already
  the definition the GPU kernels follow.
- **Recognising `decode.exp32` by name in the vectorizer:** a std function in `std.gpu` as a CPU primitive, and it is
  inlined before the vectorizer sees a call.
- **`List[f32]` inputs only:** callers keep `List[float]` rows (products, norms); converting them costs a pass each.
