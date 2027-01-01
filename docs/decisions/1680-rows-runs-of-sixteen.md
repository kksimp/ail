# 1680. `rows_*` calls of more than 16 tokens, in runs of 16

- **Status:** Accepted
- **Date:** 2026-12-19 (`rows_q4_k_s` and `rows_q5_k_s`: 2026-12-20) (landed; recorded after the fact on 2026-12-22)
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 04 — Types; bytes
- **Spec rules:** type.bytes.33, type.bytes.62, type.bytes.69, type.bytes.73, type.bytes.74, type.bytes.80, type.bytes.98 ([04-types.md](../spec/04-types.md))
- **Landed in:** #2717, #2721, #2726, #2730, #2735, #2744 (chain175, #2828) and #2836
- **Relates to:** [ADR 1346](1346-rows-fold-kernels.md), [ADR 1514](1514-rows-q5k.md), [ADR 1569](1569-rows-iq4-nl-iq4-xs.md), [ADR 1573](1573-rows-iq2.md), [ADR 1582](1582-rows-q6k-sb.md), [ADR 1636](1636-rows-fold-in-singles.md)

## Context

`block_i8` lanes hold at most 16 tokens, so a prompt pass called `rows_*` once for every 16, and each call decoded every
super-block of the weights again. For the I-quants that decode was about 22% of the sixteen-token kernel on x86-64.

## Decision

1. `rows_q4_k`, `rows_q5_k`, `rows_q6_k_sb`, `rows_iq4_xs_k`, the `rows_iq2_*`, `rows_iq3_*` and `rows_iq1_*` methods, and `rows_q4_k_s` and
   `rows_q5_k_s` take more than 16 tokens, up to 2^20, as runs of 16 one after the other. Each run is the `block_i8` of its own
   tokens, and the last run has the lanes of its count.
2. Every float is the one its token gives alone. That is the promise the methods already made, so a caller may choose any
   split.
3. On x86-64 a super-block is decoded once for up to 8 runs; the same operations then run in the same order. On ARM64
   with `sdot` the I-quants and `rows_iq4_xs_k` do the same. Everywhere else, and for a short last run or an odd last row, each
   run is a call of its own.

For `rows_q4_k_s` and `rows_q5_k_s` this was a correction, not a speed-up: a longer call passed the checks and, from reading
the code, reached a kernel made for 16 tokens.

## Amendment, 2027-01-01: the 8-bit and 4-bit block formats in singles

`rows_q8_0_s`, `rows_q4_0_s`, `rows_q5_0_s`, `rows_mxfp4_s` and `rows_iq4_nl_s` take more than 16 tokens as well. With
Intel AMX a tile of 32 rows by 8 blocks has its weights unpacked and its scales made once for all the runs; on every other
processor, and for Q5_0, each run is a call of its own.

Their floats, `sx` and `cx` lie run after run, not `row * k + token` as the methods of decision 1 have them. Measured with
the `row * k + token` layout first: a wide layer's run then writes and reads far apart, and the caller copied every run
out again, which cost more than the shared unpacking gave. Run after run, a caller that held one list a run holds the
same lists end to end.

## Measured

From the pull requests:

| what | before | after |
|---|---|---|
| `rows_q4_k`, 128 tokens, ns a super-block and token, VNNI / AVX2 | 2.78 / 3.14 | 2.45 / 2.83 |
| `rows_q5_k`, the same | 2.89 / 3.53 | 2.50 / 3.03 |
| `rows_q6_k_sb`, the same | 3.17 / 3.58 | 2.87 / 3.32 |
| IQ2_XXS 1.5B prompt, 396 tokens, 4 threads, AVX2, tokens a second (with Ail-LLM's side of the change) | 90 | 108.5 |
| IQ4_XS 1.5B prompt, 97 tokens, 1 thread, Ryzen 5900X, tokens a second | 42.5 | 44.8 |

The first four rows are from a noisy cloud machine. With `rows_q4_k` in a whole 4-thread prompt the change was within the
noise, and the ARM64 kernels were checked under qemu with no timing. The tests compare thousands of sums of each format
with each token alone, bit for bit.

## Rejected alternatives

None are recorded.
