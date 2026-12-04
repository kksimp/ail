# 1469. `ys.rows_q4_k_planes`: Q4_K rows for prompt tokens of three digit planes

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-11-28 that ail-llm's prompts get fast pure-AIL primitives with the exact path kept
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.56](../spec/04-types.md)
- **Relates to:** [ADR 1346](1346-rows-fold-kernels.md), [ADR 1389](1389-multi-token-fold-exact-mode.md), [ADR 1452](1452-rows-q4k-fused.md), [ADR 1453](1453-rows-q6k.md)

## Context

ail-llm's exact mode packs each prompt token as three `i8` digit planes (`x ~ sx * (d0 + 256 d1 + 65536 d2)`). For several
tokens, `rows_q6_k` takes them in `block_i8` lanes, three lanes a token ([ADR 1453](1453-rows-q6k.md)), but `rows_q4_k`
takes one lane a token, or one token's raw planes ([ADR 1452](1452-rows-q4k-fused.md)). So for a Q4_K_M model the Q4_K
matrices of an exact prompt block ran `block_q4_k` for the sums and then the plane join and the fold in AIL in ail-llm:
about 26 ms a token on the M2 at blocks of 64, against about 10 ms in the 8-bit mode, whose fold is the runtime's
`vec_fold_q4kk`.

## Decision

Add `ys.rows_q4_k_planes(w, xt, sx, nb, r0, r1)`: `rows_q4_k` for one to five tokens of three planes in the lanes of
`block_i8` (lanes `3j..3j + 2` token `j`), or one token's planes as they are. It runs the kernels already there:

- the block sums of `block_q4_k` (`sdot` on ARM64, `vpdpbusd` on x86-64 with VNNI);
- the plane join `vec_join3` in place ([ADR 1389](1389-multi-token-fold-exact-mode.md)), over the `sumi` and `summs` lanes;
- the fold `vec_fold_q4kk` in token lanes ([ADR 1346](1346-rows-fold-kernels.md)).

Each token gets the float the one-token `rows_q4_k` gives it on its raw planes, so ail-llm's exact mode keeps its bits.

A new name rather than a new shape of `rows_q4_k`: `rows_q4_k` with an empty `cx` already means one lane a token, and
lanes past the tokens are allowed, so `block_i8` lanes of three-plane tokens cannot be told from one-plane tokens by shape.

## Consequences

- `tests/native/run/bytes_rows_q4k_planes.ail`: 90 cases (1 to 5 tokens, extreme bytes, 1 to 7 super-blocks, rows across a
  chunk) against the loop over `sums_q4_k` with the join and fold written out, and each token against the one-token
  `rows_q4_k`.
- 2026-12-03 amendment: through ail-llm the first form made an exact 74-token prompt about 13% slower on the M2, though one
  thread was as fast or faster. Each call took a new heap block for its sums (about 50 KB, past the small-block sizes),
  and a prompt makes tens of thousands of calls from `par` tasks, so collections came often. The call now takes no heap
  memory after `rows_room`: its control words, padded scales and sums live in a buffer per thread slot, mapped outside
  the collected heap and kept in the pool block (`P_ROWS_SCR`, two words a slot). On 4 cloud cores, 15 runs of 5 tokens in
  `par`, 8,960 x 1,536: 35.1 to 17.4 ms with 8 rows a task, 21.6 to 17.1 ms with 32. `bytes_rows_q4k_planes_par` checks
  the rows from many tasks at once on two widths while others allocate.
- 2026-12-04: the same buffer (`rows_scratch`, rt/native/rows.ail) serves `rows_q4_k` for two or more tokens (the
  `--act 8` prompt, through `rows_q4k_lanes`, the one-lane form of the same code) and `rows_q6_k` for tokens in lanes
  where its two-pass path runs (three planes, or one plane without the dot product instructions). Neither allocates
  after `rows_room` now. `bytes_rows_q6kk_par` is the Q6_K check from many tasks.

## Rejected alternatives

- **Giving `rows_q4_k` a non-empty `cx` to mean one lane a token, as `rows_q6_k` does.** It changes the meaning of calls
  ail-llm makes today.
- **Telling the forms apart by the lane count.** `block_i8` rounds lanes to 4, 8 or 16, so the counts overlap.
- **The caller's own scratch list as an argument.** It adds a parameter that has nothing to do with the product.
- **A new assembled kernel that dots the three planes and joins them in registers.** The block kernels already use the dot
  product instructions, and the join and fold are assembled; one fused kernel saves storing the sums and is left for later
  if the timing shows it matters.
