# 1326. `w.dot_u4i8(x)` on `bytes`: the dot product of packed 4-bit weights and `i8` activations

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1598, issue #1629) and approved no new syntax or type for it
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.23](../spec/04-types.md)
- **Relates to:** [ADR 1324](1324-bytes-integer-dot.md), [ADR 0005](0005-x86-64-baseline-v3.md), [ADR 0006](0006-arm64-baseline-v8-2.md)

## Context

Issue #1629: decoding with a 4-bit model is 97% weight matrix-vector products. MLX 4-bit and GGUF Q4_0 and Q4_K store two
weights in a byte, so `dot_u8i8` (one byte a weight) needs the weights unpacked, which doubles the resident weights and
the bytes read, and unpacking in AIL is scalar work. The scalar two-lane form runs at about 3 billion weights a second a core.
The same issue measured a call of the byte dot at 13 ns for a block of 32.

## Decision

- **`w.dot_u4i8(x)`** on `bytes`: `w` has `n` bytes, `x` has `2 * n` (another length traps, `type.bytes.23`). The result is the exact `int`
  sum over `k < n` of `lo(w[k]) * x.i8(k) + hi(w[k]) * x.i8(n + k)`, the nibbles unsigned. Slices of variables and fields are
  read in place, as for `dot_i8`.
- **One layout rule serves both formats.** The low nibbles meet the first half of `x`, the high nibbles the second half.
  A Q4_0 or Q4_K block (weight `j` low nibble of byte `j`, weight `j + 16` high nibble) is
  `w[a..a + 16].dot_u4i8(x[c..c + 32])` with `x` in natural order. An MLX row (weight `2k` low nibble of byte `k`) needs the
  activations as the even ones followed by the odd ones per row or group; that is done once per token and shared by every row.
  The sum is over products, so the order of the weights inside a call does not matter, only which activation each meets.
- **Kernels** (`rt.vec_dot_u4i8`): x86-64 AVX2, 32 bytes (64 weights) a step: `vpand`, `vpsrlw` and `vpand` split the nibbles, two
  `vpmaddubsw` (unsigned nibble times signed byte: a pair is at most 3840 in size and the sum of two pairs 7680, so nothing
  saturates, which is why this form is exact where ADR 1324's `i8` times `i8` is not), `vpaddw`, `vpmaddwd` by ones into
  doubleword lanes; a last 16 bytes use the same on xmm. ARM64 NEON, 16 bytes a step: `and`, `ushr`, `smull`, `sadalp` (a nibble
  fits `i8`). Runs are at most 2^20 bytes so the lanes cannot overflow; the runtime adds runs and a tail under 16 bytes in scalar
  code. The AIL body of the kernel is its definition; x86-64 and ARM64 give the same bits (`tests/native/run/bytes_dot4.ail`,
  checked under qemu).
- **Cheaper short calls.** The length check of `dot_u4i8` is a compare and a cold trap block in the caller, and a block that is a
  whole run of a kernel (16 to 2^20 bytes in sixteens; for `dot_i8` and `dot_u8i8`, 32 to 2^18 in thirty-twos) is one kernel call,
  with no run loop and no tail. The kernel's constants are built in registers (building them in memory and loading them
  stalls on store forwarding and cost 11 ns a call).
- Experimental in 0.3, like the other new std methods. No new syntax or type.

## Measurements

x86-64 Linux (cloud Xeon, one core, activations in L1), `tools/perfbench/micro/dot_u4.ail`, best of 20, billions of weights a second:

| bytes of `w` per call | ns a call | `dot_u4i8` | `dot_u8i8` over the same weights |
|---|---|---|---|
| 16 (Q4_0 block) | 5.1 | 6.2 | 10.7 |
| 32 (MLX group of 64) | 5.7 | 11.1 | 19.4 |
| 64 | 6.3 | 20.4 | 29.0 |
| 128 | 8.7 | 29.4 | 40.9 |
| 4,096 | 159 | 51.6 | 48.6 |

With the activations in L1 and the weights in cache, the unpacked form is as fast or faster per weight (it does less work a weight), but it
reads and keeps twice the bytes: against weights that stream from memory (1.6 GB against 0.87 GB for the 1.5B model, #1629) the packed
form is the one that keeps up, and it needs no second copy. Both forms run well over the 15 billion weights a second a core the issue asks for
from 32 bytes a call up. About 5 ns of a call remains the slice checks and two calls; a form that does a whole row per call (a blocked dot
into a reused list) would remove it and is left for a follow-up if the per-call cost still matters after ail-llm adopts this.

## Rejected alternatives

- **Two methods, one per nibble order.** The two formats differ only in which activation each nibble meets, so one rule
  with the activations arranged by the caller covers both; a second name would be a second thing to learn (AI understanding first).
- **A `dot_u8i8` with the nibbles unpacked at load.** Doubles memory and bytes read per token (see Context).
- **`vpmaddubsw` for the existing `i8` forms.** Still rejected as in ADR 1324: it saturates for `i8` times `i8`.
- **`vpdpbusd` (AVX-VNNI) and `sdot`.** Later dispatch levels behind the same method (ADR 0005); the baseline kernels need no optional extension.
- **A blocked row form now.** More surface for a gain this PR does not need to meet the 15 billion a second a core goal in groups of 64.
