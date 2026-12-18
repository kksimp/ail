# 1602. `delta_rule`: a gated delta rule's sweep over rows of singles, outputs in registers

- **Status:** Accepted
- **Date:** 2026-12-18
- **Decided by:** AI (delegated, ADR 0076), requested through the coordinator (ail-llm parity push); the number is
  provisional until the integrator assigns one
- **Topic:** 23 — Compiler architecture
- **Spec rules:** type.coll.40, type.coll.41 (provisional)

## Context

A gated delta net (Qwen3.5's linear attention) keeps a state of `m` rows of `n` singles per head and, per token, walks
it once: each element is updated (`f = x + d[j] * k[i]`), read into the output (`o[j] += f * q[i]`), decayed
(`e = f * g[i]`) and read into the next token's key product (`u[j] += e * k2[i]`). Written as an AIL loop over the
rows with an inner loop over `j`, the inner loop is in lanes (native.vec.14) but `o` and `u` are loaded and stored
again on every row: four loads and three stores a state element where one load and one store suffice. On a 4-thread
Qwen3.5 0.8B prompt that sweep was 9% of the time and about 1.8 times llama.cpp's core time for the same step.
The vectorizer does not interchange loops or keep an accumulator down an outer loop, and float sums across lanes are
never reordered (native.vec.4), so no loop form gets there.

## Decision

`s.delta_rule(at, n, d, k, q, g, k2, ou)` on a `List[f32]` does that sweep in place (type.coll.40). `d` and `q` may be
empty (no update, no output), and `g` with `k2` (no decay, no next product), which gives the three steps a delta net
needs: a token, a token whose state is kept before its decay, and the decay alone. `o` and `u` are `2 * n` singles of
the same list, apart from the rows, so the call has one `mut` receiver and no list is made.

The numbers are those of the loop over the rows and then the columns, every operation rounded to `f32`: each column's
sums are added in row order, as the loop adds them. The x86-64 (AVX2) and ARM64 kernels take sixteen columns at a time
and keep their `o`, `u` and `d` in registers across the rows, with no fused multiply-add, so they give the loop's bits;
the last columns past a multiple of 16, and the forms the kernels do not take, run the definition in the runtime.

### Amendment (2026-12-18): `selective_scan`

A Mamba-2 step has the same shape with another order of operations: each state element `s` of head row `p` and state
column `j` becomes `e = s * a[p] + b[j] * x[p]` (the decay, then the input), and the output adds `e * c[j]` down the
state columns. `s.selective_scan(at, n, stride, a, x, b, c, ou)` (type.coll.41) is that step, `stride` apart so that one
call can take the heads of one group out of a wider state; its kernels keep 16 columns of `o`, `a` and `x` in registers.
The scan as an AIL loop already shared the loads of `o` over four state columns (ail-llm's `ssm_colg4_32`), so the gain
is smaller than for the delta rule. A separate name rather than a flag on `delta_rule`: the two orders of operations
give different bits.

### Amendment (2026-12-18): `wkv7`

RWKV-7's token step over a head's state has the same shape with two sweeps: `sa`, each column's sum of `nk[j] * x`
down the rows, then each element `e = x * w[j] + v[i] * k[j] + sa[i] * b[j]` with `y` adding `e * r[j]` down the rows
(ggml's `rwkv_wkv7` in f32). As AIL loops (ail-llm's `wkv_sa32` and `wkv_col32`), `sa` and `y` were loaded and stored
every row; `s.wkv7(at, n, w, k, b, r, nk, v, ou)` (type.coll.42) keeps 16 columns of `sa`, `y` and `v` in registers
through both sweeps. Its outputs are overwritten rather than added to, since both sums start from 0 each token. The
order of operations is the loop's, so the bits are the same.

## Rejected alternatives

- **A dot product in eight lanes with a fixed tree order, the state by rows:** llama.cpp's shape, but it changes the
  order of every sum (other bits than today's loop), needs the state transposed (prefix files keep it by columns), and
  reads the state three times a token.
- **Teaching the vectorizer to keep `o[j]` in a register across an outer loop:** loop interchange and scalar
  replacement across loops, a much larger change to native.vec, for one known use.
- **Separate `o` and `u` arguments:** built-in methods take no `mut` arguments; two outputs would be two new lists a
  token.
