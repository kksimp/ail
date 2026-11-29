# 1330. Native: `exp` in vector lanes with the scalar bits; vectors in the callee-saved registers

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #1632 from the ail-llm side
  asked for it, runtime speed only, no syntax change, no change to any result
- **Topic:** 25 — Optimization strategy
- **Spec rules:** [native.vec.7](../spec/23-native.md), [native.vec.5](../spec/23-native.md) (registers),
  [tool.perf.1](../spec/22-tools.md)
- **Extends:** [ADR 1142](1142-element-wise-vector-loops-and-list-alias-classes.md),
  [ADR 1144](1144-four-element-vector-passes.md), [ADR 1145](1145-int-lanes-with-an-overflow-mask.md)

## Context

Issue #1632 lists four gaps in the vectoriser, measured on ail-llm's kernels:

1. Integer loops over `bytes` stay scalar (no byte reads, `*`, `<<`, `>>` or carried sum in lanes).
2. A vectorised loop with eight broadcast multipliers and an accumulator reloads two of the multipliers from
   stack slots every pass, though the registers `xmm8` to `xmm13` hold idle scalar copies.
3. `exp` over a list is a scalar call per element (10.4 ns; SwiGLU is 4 ms of a 246 ms token).
4. `ail perf --explain FN FILE` needs a `main` in `FILE`, so it cannot explain a kernel of a module.

This ADR does 2, 3 and 4. Item 1 is analysed below and left open.

## Decision

1. **Vectors may live in the callee-saved registers on x86-64.** The allocator gave a `Vec2` or `Vec4` only
   `xmm0` to `xmm7`: the others are the registers a function keeps across calls, and a prologue saved only one
   `float` of each. No vector is live across a call, so only the save and restore matter: each saved vector
   register is now saved whole (16 bytes), and `Target.vec_callee` (x86-64: `xmm8` to `xmm13`; ARM64: none, it
   has 22 caller-saved registers and `d8`-`d15` keep only 64 bits) lets vectors take them.
2. **Vectors count when the allocator decides whether a loop needs holes** (ADR 0848). The scalar copies of a
   loop's broadcast values are idle inside its vector loop; with the eight splats counted, they wait in stack
   slots there and their registers are free.
3. **The two-lane loop's invariants follow the four-lane loop.** Its splats were made in front of both loops and
   all sixteen were live at once; they are now made in a block between the loops.
4. **`exp` in lanes.** `vecmap.ail` accepts `call rt.float_exp` (and `fneg`, `abs`) in a loop body, and
   `vecexp.ail` expands it into lane operations, one for one the operations of `float_exp`, branches turned into
   masks and selects. The lanes' results have the scalar function's bits (the sequence is the one of the AVX2
   kernel `rt.vec_exp`, ADR 0876, which the tensor code already checks against `float_exp`; a lane with
   `|x| <= ln 2 / 2` takes the general path with `k = 0`, the same number as the short path). `2^k` is built
   from the exponent bits, `k` read off `kf + 1.5 * 2^52`. A lane with `|x| >= 700` or a NaN is not computed:
   its pass leaves the vector loops by the mask of ADR 1145, and the scalar `float_exp` does the rest. The
   results do not change, so no designer approval is needed; this is the branch-free form the issue asked for.
   New lane operations: `vfcmp` (ordered `<`, `<=`, `>`), `vround` (floor, ceil) and `vshl`; a select is
   `b ^ ((a ^ b) & m)`. `pushes.ail` lets `float_exp` stay in a loop that keeps its push length in a register.
   `AIL_OPT_OFF=vexp` keeps such loops scalar.
5. **`ail perf --explain` on a module.** The launcher's check is `check-program --lib`, which does not hold
   `mod.main.1` against the file.

## Item 1, not done: why, and what it takes

- The loop `s += a.u8(i) * b.i8(i)` is not a list loop to the optimizer. A `bytes` read is a length test with
  a trap block and a `load8` of `str_addr + 16 + i`, so bounds-check versioning (`bce.ail`, native.bce.1) does
  not see it (`ail perf --explain`: "the loop has no list access") and the vector pass, which relies on the
  check-free copy, cannot start. A byte read needs its own access form in the lowering or a case in `bce.ail`.
- A carried `int` sum needs a vector accumulator as a block parameter. Vectors are never block parameters
  (ADR 1145) and the parallel moves at an edge move one word.
- A sound sum needs the exactness proof of the issue: the order of an integer sum does not matter only when no
  prefix can overflow, so the pass has to bound the terms (typed reads, masks, constants) and test the start
  value against the bound once; otherwise a lane sum can miss the trap of a prefix sum.
- 64-bit lanes give a `u8 * i8` multiply (`vpmuldq` on four lanes, `smull` on two) but not the 16 and 32
  elements a pass that the byte kernels (ADR 1324) reach; the speed asked for needs narrow lanes, a new lane
  width in `Vec2`/`Vec4`, the parallel-move and spill code, and both backends.
- Order: byte reads in `bce.ail`, then vector block parameters, then bounded reductions, then lane widths.

## Amendment 2026-11-29: byte reads (first slice of item 1)

Decided by: AI (delegated, ADR 0076).

The test of a `bytes` read (type.bytes.15) is lowered as `0 <= at <= len - w` with a branch to a block that
notes the length and traps, which `bce.ail` did not see (it knows `get`, `set` and `bounds`). It is now one more
access of a versioned loop (native.bce.21): `at` is the counter, a fixed value, a constant or `a + i`, the
guard tests `0 <= at` and `at + w <= len` for every pass the bound allows, and the copy jumps past the test and
past the overflow check of `a + i`. The original loop is the fallback, so a trap names the same read and range.
`AIL_OPT_OFF=bytesbce` keeps the tests.

- **A dedicated loop-splitting pass** (a new file that clones the loop and runs it up to a computed limit) was
  rejected: `bce.ail` already has the guard, the copy and the live-value plumbing, and the new reads need
  only one more way to build a need.
- **Reads through `b[i]`** (`rt.bytes_at`, trap kind 12) are not covered: they are a call, not a load.
- Result: `s += a.u8(base + i) * b.i8(i)`, 512 KiB rows, 2000 rows: 0.466 s before, 0.331 s after. The loop is
  not in lanes yet; vector block parameters, bounded integer reductions and narrow lanes (ADR 1332) follow.

## Rejected alternatives

- **A fast path in the runtime kernel only** (`rt.vec_exp` on lists). Covers `exp` over a whole list, not
  `g / (1 + exp(-g)) * u` in one pass, and ARM64 has no kernel.
- **A vector `exp` that differs in the last bits** (as a C library's does). Breaks the rule that a vector loop
  gives the scalar loop's bits (native.vec.4).
- **Freeing `xmm14` and `xmm15`, the scratch registers**, for the allocator ("all 16"). Every instruction that
  reads a spilled operand or writes in two steps uses them; 14 registers cover the loops measured.
- **A select operation** (`vblendvpd`, `bsl`). Three operands need three scratch registers for spilled ones;
  `xor`, `and`, `xor` need two.
- **Counting the splats only, not holes, to free the registers.** The scalar copies are live in the block that
  makes the splats, so only the cut live range (holes) lets the vectors have their registers.

## Result

Cloud Xeon (AVX2), one core, the program built by this tree and by main (cdb9660a), best of 6.
`tools/perfbench/micro/vexp.ail`: SwiGLU `[g[i] / (1.0 + (-g[i]).exp()) * u[i] for i in 0..n]`,
n = 250,880: 6.39 ns per element before, 2.49 after (2.6 times). ail-llm's `group4` loop (eight multipliers,
nt = 256): 0.0955 ns per multiply-add before, 0.090 after, with no stack reload in the vector loop. Tests:
`tests/native/run/vmap_exp.ail` (11 lengths, 12 edge arguments, SwiGLU; every result equal to the scalar
`exp`) and `vmap_regs.ail` run on x86-64 and, under qemu, on ARM64 with the same output. Mac timings (ARM64) wait for
the final Mac batch; the ARM64 expansion is 2 lanes of about 50 operations, and `AIL_OPT_OFF=vexp` is the way
back if it is slower there than the scalar call.
