# 1352. Q4_0, Q8_0 and Q4_K kernels on Metal as `std.gpu.quant`

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.14, std.gpu.15, std.gpu.16 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1349](1349-gpu-integer-kernels.md), [ADR 1322](1322-accel-capability-offload.md); kksimp/ail#1599, #1698 item 4

## Context

ADR 1349 put `block_u4i8` on Metal. ail-llm also reads GGUF files (Q4_0, Q8_0, Q4_K), whose CPU kernels are `block_q4_0`,
`block_q8_0` and `block_q4_k` ([ADR 1344](1344-block-q-multi-token.md)). The GPU is the road past the CPU memory wall.

## Decision

A new module `std.gpu.quant` (`std/gpu/quant.ail`, so `std/gpu/gpu.ail` and the u4i8 lane's files are not touched) holds one
MSL kernel a format and its `Job` builders. A thread is one (row, block, lane); its output index is its thread number, which
is the CPU's `List[int]` layout (Q4_K: two sums a block, `sumi` then `summs`). Integer math only, exact against
`type.bytes.30`. Blocks of 18 and 34 bytes are read as 16-bit halves (they are only 2-byte aligned); Q4_K blocks (144 bytes) as
32-bit words. A free function, not a `Device` method, makes each pipeline and job, since a method cannot be added to another
module's type. Weights are uploaded once and the jobs chain in one `run_all`; `--accel` is not involved.

The arithmetic and indexing of the kernels are checked off a Mac by `tools/gpu/msl-check/run.sh`, which extracts the MSL from
`quant.ail` and runs it thread by thread in C++ against the sums of `type.bytes.25` (a stand-in for the Metal vector types;
it does not compile MSL). `tests/cases/std_gpu_quant.ail` compares the real GPU with the CPU on a Mac.

Slice 2 (rule std.gpu.23), after the M2 run of slice 1 (head, one token: Q4_0 70, Q8_0 53, Q4_K 67 GMAC/s against the CPU's
28, 37 and 24; eight tokens: Q4_K 86 against 19, but Q4_0 85 and Q8_0 60 behind the CPU's 108 and 111): `*_rows` kernels, the form
the `block_u4i8` lane found fastest (4 rows a thread, 16-bit products, 130 against 85 GMAC/s). A thread is (group of `rpt` rows,
block) and loops over the lanes, so the weights are loaded and unpacked once and the activations once for `rpt` rows. Q4_0
(`(nib - 8) * x`, at most 1024) and Q4_K (`nib * x`, at most 1920) sums stay in `short` lanes (8 products a lane); Q8_0 products
(up to 16384) are widened to `int` before adding, since two of them can reach 32768. `rpt` is a `#define` put before the source.
`tools/perfbench/micro/gpu_quant.ail` times the one-row kernel and `rpt` 1, 2, 4 and 8 side by side; the M2 table picks the
default for ail-llm.

M2 table of slice 2 (head, GMAC/s, one token / eight tokens; CPU in brackets): Q4_0 rows4 114 / 175 [25 / 106]; Q8_0 rows4 67 / 90
[37 / 110]; Q4_K rows2 104 (one token) and rows1 123 (eight) [25 / 20]; 8 rows a thread is slower everywhere (Q4_K 13). The defaults
(`q*_default_rpt`) follow it. Q8_0 with eight tokens still trails the CPU's sdot, so slice 3 adds a `float` form of the Q8_0 kernel
(`fma` on exact integers: 32 products of at most 16384 stay below 2^24), measured by the same bench (`rowsf`).

Slice 3 measured the `float` Q8_0 form (head, 8 tokens: rowsf2 154, rowsf4 157 GMAC/s against rows4 90 and the CPU's 103; one token 68, as rows4): it is the Q8_0 kernel to use, with `rpt` 4. The sums are equal on the M2.

Chained (16 jobs in one `run_all`, M2, head, 8 tokens): Q4_0 181, Q8_0 161, Q4_K 125 GMAC/s against the CPU's 106, 110 and 20; one
token 128 and 120 (Q4_0, Q8_0) against 50 and 39. The MLP shape (8960 rows) at one token only ties the CPU (51, 56, 67 against 50,
44, 40): about 200 to 270 us a job for 14M multiply-adds, half the head's rate, so each dispatch costs a fixed time of its own,
not the kernel. A SIMD-group or threadgroup form does not touch that. The fix is fewer, larger dispatches: matrices that share
the activations (gate and up, q, k and v) are uploaded stacked in one buffer and run as one job over the stacked rows, with
the existing kernels and the same sums. `gpu_quant.ail` measures the stacked sizes (`mlp x2`, `mlp x4`).
Measured (M2, chained, GMAC/s, one token; CPU about 40 to 50): MLP alone Q4_0 51, Q8_0 56, Q4_K 67; stacked x2 99, 64, 80; stacked x4
113, 71, 102. At eight tokens stacked x4 gives Q4_0 176, Q8_0 154, Q4_K 123 against the CPU's 105, 122 and 24. So ail-llm should stack gate and
up (and q, k, v) in one uploaded buffer.

## Rejected alternatives

- **Add the kernels to `std/gpu/gpu.ail`:** the u4i8 lane edits that file; a new module has no merge conflicts.
- **A Q4_0 kernel that works on `sum(nib * x) - 8 * sum(x)`:** the same integers but a second pass over `x`; the direct form is as exact.
- **SIMD-group kernels first:** speed work waits for a measurement on the M2.

## Consequences

Not done yet: choosing the default `rpt` from the M2 table, a SIMD-group form, activations quantised on the device, and
the finished float of a row (Metal has no `double`, see ADR 1349). Unmeasured until the Mac run of `gpu_quant.ail`.
