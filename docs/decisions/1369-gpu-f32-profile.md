# 1369. An f32 decode profile on the GPU, kept beside the exact binary64 one

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-30
- **Decided by:** the designer chose the fastest path with the exact one kept as an option (2026-11-30); the rest AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.25 and std.gpu.26 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1351](1351-gpu-exact-decode.md); kksimp/ail#1599

## Context

ADR 1351's exact profile gives the CPU's bits, and on the M2 it is far from the target: software 64-bit integer arithmetic holds the
row fold to about 0.5 G group terms a second (the 151,936-row head fold takes 14.7 ms, a whole token's folds about 100 ms), and
attention and norms cost milliseconds more. A token at 70 tok/s has 14 ms.

## Decision

A second profile, `f32`, with the same ops in single precision. It is defined by its order of operations, which CPU and GPU share, so
`samebits` holds inside the profile: every `+ - * /` and `sqrt` is a correctly rounded `f32` operation (Metal `float` with fast math
and contraction off; AIL's `f32` type on the CPU, whose `f32` operations are correctly rounded), `exp` is `exp32` (Cephes' `expf`
with explicit operations, `x >= 88` gives infinity, `x < -87` gives 0), a dot is the 16-lane order with every product and sum rounded
to `f32` (`dot32`; `List[f32].dot` adds in `float` and is not it), the other sums are in order, and `float(v)` of an integer sum
rounds to nearest even. The kernels are `tools/gpu/msl/ops32.h`, checked as C++ against the CPU expressions
(`tools/gpu/test_msl.sh`), with `exp32` and `dot32` in AIL checked bit for bit against the C++ (3,000 arguments). The exact profile
stays selectable: a program opens `Ops` or `Ops32`. Hashes of the f32 profile differ from the exact one's and are the same on every host.

Accuracy at model shapes with random data (`tools/gpu/accuracy32.cpp`), largest error relative to the largest magnitude of the
vector: RMSNorm 1.2e-7, SwiGLU 1.3e-7, MLX fold of 48 groups 2.2e-7, attention over 512 positions 5.2e-7. A check on a real model
(logits and tokens against the exact profile) belongs to the ail-llm integration.

**A whole layer in the profile (2026-11-30, the layer lane).** `std.gpu.layer` gains `open32` and `Kernels32.pack`
(std.gpu.20, `tools/gpu/msl/layer32.h`): the activation packing of a 4-bit product with `f32` numbers, the same expressions as
std.gpu.17. The rounding to an integer is exact in `f32`: the scaled input is under 2^24 in magnitude, so its integer part and its
fraction are both representable. The whole-layer check of [ADR 1353](1353-gpu-layer-check.md) has an f32 profile: the CPU side is
the layer written in AIL's `f32` (`layer_cpu32` of `tools/gpu/layer/layer.ail`), the device side the same plan with the kernels of
`Ops32` and `Kernels32`, and the 15 vectors must be equal bit for bit. In the cloud the plan replays as C++ compiled with
`-ffp-contract=off`: three small shapes and the model shape (1536 wide, 12 heads, position 80), no difference.

**A whole token (2026-11-30, the layer lane).** Measured on an M2 at 5e737bdf, one f32 layer of the model shape with every
vector equal to the CPU's: 7.0 ms at position 255 and 4.8 ms at position 1023, 33 dispatches in one command buffer; the integer
product (`u4i8`, 7 dispatches) and its fold are most of it. To cut dispatches, the products that share an input are stacked
(std.gpu.21): q, k and v are one product of `dim + 2 * w` rows and gate and up one of `2 * ffn`, read by `kv_append_at` and
`swiglu_at`; a layer is then 24 dispatches. `tools/gpu/layer/layer.ail token [POS [LAYERS]]` builds a whole token as one plan
(28 layers, the final RMSNorm, the output product over 151,936 rows, `argmax`), runs it in one command buffer, compares every
layer's output, the logits and the token with the layer in AIL `f32`, and prints the milliseconds and tokens a second; only the
4 bytes of the token come back. A token of 3 small layers replays as C++ in the cloud with no difference. The weights are made up
(4-bit, one scale and bias a group of 64), so the time is that of the shape, not of a model file.

**The first whole-token run and what follows (2026-11-30).** M2, 80bc6695, 28 layers and the head, 677 dispatches in one
command buffer, 30 vectors equal to the CPU's: 85.7 ms at position 255 (11.7 tokens a second), 95.0 ms at 1023. By op, each
dispatch waited for alone (so with its own submission cost): the integer product 62.7 ms, fold 38.7, attention 25.3, packing
25.2, RMSNorm 18.6, the adds 14.2. Two things follow. (1) Most small dispatches cost their submission, not their work, so
neighbours are fused (std.gpu.21: `rms_pack`, `swiglu_pack`, `attn_sum_pack`, and `fold_rows`, one thread a row with the bias
and the residual): 17 dispatches a layer, same bits. (2) The product is the floor. A token reads 0.77 GB of 4-bit weights, and
with three digits an activation the kernel does 4 lanes of work for each (about 100 GMAC/s measured, 6.2 GMAC a token). With
one digit (`planes` 1, 8 bits an activation, scaled by the group's largest magnitude) it does 1.5 GMAC, where the measured 131
GMAC/s is close to what the memory can deliver. One digit changes the numbers of the profile (it is a coarser quantisation of
every product's input), so it is offered and measured, not the default; its accuracy on a real model is not measured yet.
`layer.ail token POS LAYERS plain|fused|fused1` times the three forms.

**Second token run (2026-11-30, 730f0d63, the Mac under load 5 to 7).** All three forms give the CPU's bits. Position 255:
plain 89.0 ms, fused 103.5 ms, fused with one digit 73.0 ms (13.7 tokens a second). Fewer dispatches did not make the token
faster, so the time is in the work of a few kernels, not in the count: the one-digit product still took 40 ms for its 113
dispatches where 1.5 GMAC at the measured rate would be 12. `layer.ail token` therefore also prints what each op costs inside
the one command buffer (the token without that op's dispatches) and the slowest single dispatches. `rope_qkv` joins the
fused jobs (16 dispatches a layer), and `rms_pack` takes its factor from `rms32_k` of `fold32.h`.

**Third token run (2026-11-30, 3addef40, load 4.5 to 5.1).** Fused 107.7 ms, one digit 90.5 ms at position 255, all bits
equal. The token without its folds took 46 to 62 ms less, the largest single cost, and the slowest dispatches were the folds
of the down product: 1,536 threads each walking 140 groups alone, about 2 ms. A GPU thread's serial walk is slow whatever the
total work (the 151,936-row output fold of 24 groups took the same 2 ms). So the fused kernels were rewritten to give each
term its own thread and leave one thread only the sums the order fixes: `fold_rows` is a threadgroup of 32 a row
(`fold32_term`, as `fold_f32`), and the three packing kernels a threadgroup a group, each thread bringing its own number and
writing its own digits. Rejected: one thread a row or a group (what was measured); adding terms in a tree (changes the bits).

**Fourth token run and the fused product (2026-11-30, 7bb88f47, load 2 to 3, 452 dispatches).** All bits equal. Position
255: fused 73.0 ms, one digit 48.5 ms (20.6 tokens a second); position 1023: 80.1 and 56.5 ms. Inside the one-digit token
the integer product cost about 16 ms, the folds 17, RMSNorm and packing 9, attention 7. The product and its fold are
therefore replaced by the one kernel of std.gpu.37 (`fold_u4i8`, ADR 1371), which never stores the integer sums: the
packing kernels write a plane a buffer, as that kernel reads them, the q, k, v bias moves into `rope_qkv`, and the fused
forms take the RMSNorm's sum of squares in the 16-lane order (mode 1) so that no thread adds 1,536 numbers alone. A layer
is 14 dispatches, a 28-layer token 395. The cloud replay gives the CPU's bits for the three forms; the Mac time is not
measured yet.

**Fifth token run (2026-11-30, 8e5e095b, load 2.6 to 4.2, 395 dispatches).** All bits equal; position 255: three digits
73.5 ms, one digit 48.4 ms: the times of the run before, so storing the integer sums was not the cost. The one-digit token
without its products takes 15.6 ms: the products are 33 of the 48 ms, 1.5 GMAC at about 47 GMAC/s where the block kernel
alone measured 131. A row of the usual products has 24 groups, so a threadgroup of 32 gives a thread 64 weights and then
two barriers. `k32.product` is the same product with the threads of a row a constant (1 to 32; with 1 nothing is shared
and there is no barrier), and `layer.ail token POS LAYERS FORM THREADS` times a token with it, by product (q, k, v;
output; gate and up; down; head).

**Sixth run: threads a row (2026-11-30, 8c9c90fb).** One digit, position 255, bits equal in every setting: 1 thread a row
378 ms, 2 213, 4 117, 8 73.3, 32 45.4 (22.0 tokens a second), `fold_u4i8` 47.2. A thread's own speed is the limit, not
the barriers: the time falls with every thread added, and at 32 a row only 24 work (a row has 24 groups). 

**Seventh run: layouts (2026-11-30, dea3c49f).** The kernel took threads a group and rows a threadgroup, and declared 16
KB of threadgroup memory for them where it had declared 2. With the layout of the run before (32 threads a row) the token
went from 45.4 to 133.0 ms, bits equal. One thread a group 128.0, two 120.8, four 119.3; four rows a threadgroup 64.2;
with the weights not read 97.2, with the terms not added 92.2. So on the M2 a dispatch pays for the threadgroup memory
its kernel declares, by threadgroup, more than for its arithmetic or its weights. `k32.product` is therefore compiled for
32, 64, 128, 256 and 512 terms and a job takes the smallest that holds `rpt * groups`; the split of a group over threads
is dropped (3 to 7%). Not measured yet. Rejected: one kernel with room for the largest product (what was measured).

**Eighth run: no layout wins (2026-11-30, 56f4e546).** With the smallest memory: `fold_u4i8` 46.8 ms, 32 threads a row
53.2, one thread a group 48.8, with 2, 4 and 8 rows a threadgroup 48.1, 46.7 and 47.3. The terms not added 47.7 (the
ordered sum costs 1 ms); the weights not read 37.0. So the 16 KB was a cliff and not a slope, and 21 ms of product time
is neither the weights nor the sums.

**Ninth run: the dispatches themselves (2026-11-30, 2a4895e4 and 137f896d).** Every dispatch cut to one threadgroup: 25.9
of the token's 47.2 ms. Two and four tokens in one command buffer: 95.1 and 192.4 ms, so a command buffer has no fixed
cost. A cut dispatch costs 28 us with 3 buffers and no constant (`add`), 57 with 3 and 6, 107 to 133 with 10 and 13 (the
products): about 5 us a binding. `Device.dispatch` sent one message a buffer and one `setBytes` a constant, each with
its selector looked up from a string. `Device.run_all` now looks its three selectors up once, keeps one slot a distinct
constant in a buffer made for the batch, and binds a job's buffers and constants with one
`setBuffers:offsets:withRange:`: three messages a dispatch. Kernels and their arguments are unchanged. Its Mac time is
not measured yet. Rejected: packing a kernel's constants in one struct argument (every kernel and its replay would
change for the same effect).

**Tenth run: after the dispatch fix (2026-11-30, d234f8cd).** All 11 std.gpu tests pass and the bits are equal. One
digit, position 255: 30.7 ms (32.5 tokens a second, from 48.0); three digits 54.6. The cut dispatches take 9.7 ms (15 us
with 3 bindings, 29 with 23). With the overhead gone the layouts differ: 4 rows a threadgroup 27.6 ms (36.2 tokens a
second), 8 the same, 1 30.6; the down product is slower with 3 rows a threadgroup (512 terms of memory). With the
weights not read 16.9 ms: the weights and the integer sums are 10.7 ms, 0.77 GB at 72 GB/s, which is the memory's rate.
So the token plan now takes `k32.product` with 4 rows a threadgroup while that is 128 terms and 1 otherwise, and the
product adds the residual itself (`has_res`): 12 dispatches a layer. Not measured yet.

**Eleventh run (2026-11-30, 7d86a0c5 and ea8617fe).** One digit 27.0 ms at position 255 (37.1 tokens a second), 35.4 at
1023, bits equal, 339 dispatches. Three digits were slower with `k32.product` (66.1 ms against 54.9 with `fold_u4i8`):
it walked the weights once a plane. Reading each weight word once for the three planes: 49.5 ms. By attention kernel at
position 1023: the 16-position dots of the weights and the values 7.1 ms of the token, the softmax 2.7, the scores 1.5,
the sums 1.2. The dots run at about 6 GMAC/s, a tenth of a product's rate: a thread makes one output from 16 rows of the
value cache, and its neighbours read other rows. `k32.attn_blocks` makes four outputs a thread and orders the threads
so that neighbours read the same rows. Not measured yet.

**Twelfth run (2026-11-30, 756fb5eb).** With `k32.attn_blocks`: position 1023 31.6 ms (from 36.8), 255 28.2, bits
equal. The softmax is now the slowest attention kernel at 1023 (2.7 ms of the token; a cut dispatch costs 91 us where
the others cost 25): one thread adds the 1,024 `exp32` values in order. `k32.attn_softmax16` takes that sum in the
16-lane order (`dot32` of the values and ones), as mode 1 of the RMSNorm does: the fused forms of the token plan use it
and their CPU reference does the same. It changes the numbers by the order of one sum, so it is a choice beside
`Ops32.attn_fast`, not a replacement. Not measured yet.

**Thirteenth run (2026-11-30, b084fdf5, then a patch on da6fd748).** With `attn_softmax16`: one digit 27.9 ms at
position 255 (35.8 tokens a second) and 30.0 at 1023; three digits 49.6 and 51.1; bits equal. What is left is the weights
(10.7 ms at the memory's rate) and the dispatches (about 8 ms for 339). A layer cannot be one or two dispatches: the
threads of different threadgroups cannot wait for each other, a threadgroup has at most 1,024 threads, and a product
needs hundreds of thousands, so each change of shape (a vector's sum, a product's rows, a head's positions) is a
dispatch. Rejected by measurement: a head's scores, weights and value dots in one threadgroup of up to 1,024 threads
(10 dispatches a layer in place of 12): 29.3 ms at position 255 and 36.3 at 1023 against 28.1 and 30.0, bits equal.
Twelve threadgroups leave most of the GPU idle, and the saved dispatches are worth less than that.

**By op at b084fdf5 (the token without the op, position 255, one digit, 27.9 ms).** Gate and up 9.1 ms, down 7.3, head
2.5, q, k, v 1.5, output 1.5: the products are 21.8 ms, 1.54 GMAC at 71 GMAC/s. RMSNorm and packing 1.9, attention 2.1,
SwiGLU 0.6, rotation 0.2. The down product does half the work of gate and up in four fifths of its time: its rows have
140 groups, one thread a group, and `fold_u4i8` (rounds of 32 groups) was the faster kernel for it (5.8 ms). So
`k32.product` takes `rounds`, and the plan uses rounds of 32 for a row of more than 32 groups. `layer.ail stream` times a
kernel that only reads a buffer, for the rate the memory gives a product. Neither is measured yet.

**Fourteenth run: rounds and the memory's rate (2026-11-30, a patch on da6fd748).** Rounds of 32 for the down product:
28.1 ms, no gain over one thread a group in the token (kept: it needs 32 terms of memory, not 256). A kernel that only
reads a 256 MB buffer: 83.4 GB/s reading `uint4` (16 bytes a load), 36 GB/s reading `uint` at 16 words a thread or
more. The products read their weights a `uint` at a time and move 35 GB/s. So `layer32_u4i8` and its three-plane form
now read the weights and the activation bytes as `uint4`. Not measured yet.

**Fifteenth run: full threadgroups (2026-11-30, patches on da6fd748).** The 16-byte loads changed nothing in the token
(a noisy run; kept, they cost nothing). Every earlier sweep of threads a row used threadgroups that were not multiples
of 32 threads. In threadgroups of 32 or 64, one digit, position 255, bits equal: one thread a group (24 a row, 4 rows)
30.2 ms; 8 threads a row 25.7 (39.0 tokens a second); 4 threads a row, 8 rows: 28.4 but the fastest gate and up and
head (15.2 and 2.3 ms alone against 16.6 and 2.5); 16 threads a row, 2 rows: the fastest down (12.2 against 13.2). So a
thread that does several groups is faster as long as its threadgroup fills the GPU's groups of 32, and the plan takes 4
threads a row and 8 rows for a row of up to 32 groups and 16 threads and 2 rows for a longer one. With one thread a row
`k32.product` now shares nothing and has no barrier, whatever `rpt` is.

**Sixteenth run: the per-shape default (2026-11-30, the same patches).** One digit: 24.3 ms (41.1 tokens a second) at
position 255 and 26.0 ms at 1023; three digits 43.9 and 46.0 ms; bits equal to the CPU reference in every one. Forced
layouts, one digit, position 255: one thread a row and 32 rows 26.3 ms; 2 threads and 16 rows 35.7; 8 threads and 4
rows 25.9. The per-shape default stays.

## Rejected alternatives

- **Exact only:** the target speed is out of reach on this hardware.
- **f32 only:** loses the bit-for-bit link to today's CPU hashes, which Kaleb wants kept as an option.
- **`List[f32].dot` as the f32 dot:** it adds in `float`, which the GPU cannot do.
- **f16 activations between ops:** smaller traffic, but each op rounds to 11 bits; not measured, left for later.

## Consequences

Not done: the model-level accuracy check, wiring into ail-llm, Mac timings of the
kernels (`tools/perfbench/micro/gpu_ops32.ail`).
