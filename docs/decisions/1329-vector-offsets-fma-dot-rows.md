# 1329. Vector loops at a fixed offset and with `mul_add`, and `dot_rows`

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); no syntax changes (issue #1628, from the
  ail-llm side)
- **Topic:** 23 — Native, 04 — Types
- **Spec rules:** [native.vec.8](../spec/23-native.md), [type.coll.38](../spec/04-types.md)
- **Relates to:** [ADR 1142](1142-element-wise-vector-loops-and-list-alias-classes.md),
  [ADR 1144](1144-four-element-vector-passes.md), [ADR 1145](1145-int-lanes-with-an-overflow-mask.md),
  [ADR 1316](1316-list-dot-and-mul-add.md)

## Context

ail-llm's attention at 600 positions is the scalar half of the value mix `out[i] += w * vc[b + i]` (hd 128, 0.55
ns per element), the scores as one `dot` call per position, and a `mul_add` loop that ran scalar and slower than
`a * b + c` (0.70 against 0.55). Three gaps in the vectoriser and in `dot`:

1. native.vec.4 rejected every access with an offset.
2. A loop using `mul_add` stayed scalar.
3. A 64 to 128 long `dot` is latency bound (a horizontal reduction and three calls per row).

## Decision

- **Offsets (native.vec.8).** `vecmap.ail` takes an index `counter + c` (an unchecked `add` of a counter and a
  value defined before the loop or a constant of the body) and an element offset the address folding left in
  `ldx`/`stx` (`xs[i + 1]`). The vector loops carry the counter in bytes; the offset is `8 * c`, made once before
  the loops, and one `add` per pass makes the access's byte index (a constant offset stays in the access's
  displacement). The peeled iterations (native.vec.5) align the first store's real address. The bounds checks are
  those bounds-check versioning (native.bce.1) already hoisted, so no lane reads or writes outside the lists. Two
  accesses are the same element number only when they have the same counter, the same offset value and the same
  element offset; otherwise the two lists must be known to be different lists (native.fwd.4, `alias_apart`), as
  for two counters. So `xs[i] = xs[i + 1] * 2.0` and `xs[i + 1] = xs[i]` on one list stay scalar.
- **Vector `mul_add`.** MIR `vfma` (a, b, c): `a * b + c` on each lane of a `Vec2` or `Vec4`, one rounding, the
  scalar `fma`'s bits. x86-64: `vfmadd213pd` (FMA3 is in the baseline, ADR 0005); ARM64: `fmla` into an
  accumulator that is neither factor's register (v29 saved on the stack when both factors and the result are
  spilled). `Vec4` on ARM64 is two `fmla`s (vec4.ail).
- **`v.dot_rows(m, stride, n)` (type.coll.38).** The `n` dots of `v` against the rows of `m` that start `stride`
  elements apart, as one list; each element has the bits of `v.dot(row)`. One runtime call, bounds checked once,
  slices read in place. The kernel `rt.vec_dot16x2` runs two rows at once: eight independent partial-sum chains
  hide the add and reduction latency that bounds a single short row; each block of `v` is read once. The bits
  of each row are those of `rt.vec_dot16` (the same 16 partial sums and the same halving).

## Measurements

x86-64 Linux, cloud Xeon, 4 cores shared with other work (best of seven; `tools/perfbench/micro/vecoffset.ail`),
`main` cdb9660a against this branch:

| Loop (128 elements, 600 positions) | main | branch |
|---|---|---|
| `out[i] += w * vc[b + i]`, ns per element | 0.58 | 0.38 |
| `out[i] = w.mul_add(vc[b + i], out[i])` | 0.81 | 0.36 |
| `c[i] = a[i].mul_add(k, b[i])` | 0.47 | 0.21 |
| 600 dots of 128: a loop of `dot` and `push` against `dot_rows`, ns per row | 31 | 27 |
| the same, 64 long | 17.6 | 13.4 |

ARM64 runs under emulation only (`qemu-aarch64-static`, the three tests below match the x86-64 goldens); Mac
timings come with the gate run.

Tests: `tests/native/run/vmap_offset.ail`, `vmap_fma.ail`, `dot_rows.ail` and the two traps `dot_rows_trap.ail`,
`dot_rows_neg_trap.ail`. Each vector loop's output is compared with the scalar loop's.

## Rejected alternatives

- **`out.add_scaled(vc[b..b + hd], w)`, an in-place axpy over a slice.** A new method for what the loop already
  says; with the offset accepted the loop is as fast and needs nothing new to learn.
- **Fusing `a * b + c` in loops.** Changes the bits of existing programs; fusing stays opt-in (ADR 1316).
- **Four rows at a time in `dot_rows`.** Four rows need sixteen 256-bit accumulators; the baseline has sixteen
  registers and the kernel needs temporaries. Two rows already cover the latency (a third of the gain at 64
  elements, a fifth at 128).
- **A `Tensor` form (`matmul`) for the scores.** The scores are one vector against a window of a cache with a
  stride, not a tensor; the tensor lane has its own kernels.
- **Making the single `dot` cheaper instead.** Issue #1629 does that for its own kernels; `dot_rows` only calls
  the same `rt.vec_dot16` blocks.

## Not done

- An index `counter - c` or `c - counter` (a reversed or negative offset), a counter scaled by a constant, and an
  offset on a second counter that is a different value from the loop's own.
- Four-row `dot_rows` and a batched form for `List[f32]` kernels (the rows are computed in `float`, then rounded).
