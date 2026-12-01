# 1332. `std.lane`: fixed-width byte-lane values for quantized-weight kernels (kksimp/ail#1647, form 1)

- **Status:** Proposed
- **Date:** 2026-11-28
- **Decided by:** the designer chose form 1, byte-lane operations, with no syntax change (kksimp/ail#1647); the module shape AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 — Standard library; 23 — Native
- **Spec rules:** `std.lane.*`, written in PR 1 of the plan (`docs/spec/std-lane.md`); `native.inline.2` (PR 5, [23-native.md](../spec/23-native.md))
- **Relates to:** ADR 1324 (`dot_i8`, `dot_u8i8`), the `dot_u4i8` change (#1655), ADR 1145 (int lanes), ADR 1144 and `compiler/mir/vec4.ail` (a 4-lane value split into two 2-lane values), ADR 0923 (scalar replacement), ADR 0940 (inliner cost model), ADR 0571 (key functions inline), kksimp/ail#1639 (ranges), ADR 0005, 0006, 0008

## Context

Every quantized format of GGUF and MLX reduces to `w[i] = d * sc[j] * (u[i] - z) - dmin * mn[j]` with `u` a code of at most 8 bits.
The kernel of every format is "unsigned byte times signed byte, summed per group"; a format differs only in a 2 to 6
instruction unpack of 32 codes. One C kernel with per-shape unpackers runs 14 to 29 GMAC/s a core; `row4` in AIL runs
3.1 and `dot_u8i8` per group 5.4 (#1647). A std function per format (22 formats, three instruction sets) does not scale,
and a declarative block description (form 2) was not chosen. The kernels must be AIL code, so the checker can reason about them.

## Decision

1. **Lane values are ordinary types of a new std module, `std.lane`.** No core type, no syntax, no operator
   overloading; every operation is a named function or method. `docs/spec/04-types.md` keeps "SIMD vector types: not yet
   designed" (this module is experimental, ADR 1305 rule, and is not that design).
2. **Types** (signedness is in the name, so no operation guesses it): `U8x16 I8x16 U8x32 I8x32 I16x8 I16x16 I32x4 I32x8
   F32x4 F32x8`. 16 bytes is the NEON register and the `pshufb` group; 32 bytes is an AVX2 register. A wider value
   (64 bytes) is a later addition; the compiler already splits a wide value for a narrower target (`vec4.ail`).
3. **Definition = the AIL body.** Each type is a `struct` of integer words and every operation has a plain AIL body
   over them. That body is the meaning on every target, as the bodies of `rt.vec_dot_*` are for their kernels
   (ADR 1324). A lane value that a program stores in a list or passes to a function that is not inlined stays that
   struct: correct, and slow. `ail check` reports no error for it; `ail explain --lanes` lists each lane value that
   was not kept in a vector register and why.
4. **Operations** (exact integer meaning, the same bits on x86-64 and ARM64):
   - memory: `U8x32.load(b bytes, at int)` (bounds checked as `bytes` reads are, `type.bytes.4`; read in place),
     `push_to(mut out List[u8])` (`bytes` is immutable, so a store appends to a list), `splat(v int)`, `bcast16(b bytes, at int)` (16 bytes to both halves);
   - bitwise: `and or xor`, `shl(n)` and `shr(n)` with `n` a constant, per lane width (`shr` logical for `U*`,
     arithmetic for `I*`);
   - table: `tbl(table U8x16, idx U8x16) U8x16`: byte `idx[i] & 15` of `table`, and 0 when `idx[i] >= 128`
     (`pshufb`; `tbl` on ARM64); on 32 bytes, per 16-byte half;
   - arithmetic in lanes is **wrapping**, named so (`wrapping_add`, like the `int` method) and `sat_add` for
     saturating; a lane never traps (ADR 1145 pays a mask for traps; a kernel does not want it);
   - widening products: `madd_u8i8(a U8x32, b I8x32) I16x16` = adjacent pair sums `a[2k]*b[2k] + a[2k+1]*b[2k+1]`
     **saturated to `i16`** (`vpmaddubsw`; `umull`/`smull` + `sqadd` on ARM64), so it is defined for every input
     and needs no range facts; `madd_i16(a I16x16, b I16x16) I32x8` = exact pair sums, wrapping only for the
     single case `-32768 * -32768` twice (`vpmaddwd`; `smull` + `addp`);
   - `dot4_u8i8(acc I32x8, a U8x32, b I8x32) I32x8`: `acc` plus the exact sum of each group of four products
     (VNNI `vpdpbusd`, ARM64 `usdot`; where those are missing the compiler uses `madd_u8i8` only when the lane ranges
     prove no saturation (#1639) and the widening form otherwise; the result bits are the same);
   - conversions: `i8_to_i16`, `u8_to_i16` (low or high half), `pack_sat` (`vpackssdw`, `sqxtn`), `to_f32(I32x8)`,
     and reductions `hsum8(a..h I32x8) I32x8` (eight vectors to one vector of eight sums) and `sum(I32x8) int`.
5. **Generics and inlining.** A kernel is written once and takes its format's unpacker as a function parameter:
   `fn dot_blocks[U](w bytes, x bytes, n int, unpack U, mut sums List[int])`. A function name or closure passed
   for such a parameter is **always inlined** (the call site is monomorphised, as key functions are, ADR 0571), so
   lane values never cross a call in registers. Calls the inliner declines pass lane values through the stack
   (rule 3). The cost model of ADR 0940 is unchanged; this adds one rule: a callee whose parameters or result are
   `std.lane` types and whose body is under 200 MIR instructions is inlined.

   *How PR 5 does it.* A function value is a heap closure object that its callee calls with `icall`, and no callee with
   an `icall` is inlined (ADR 0940), so nothing monomorphised a closure argument. `compiler/mir/specialise.ail` runs
   first in `inline_module`: a call that passes a closure the caller built (`rt.fnlit_new` and the store of its code) for
   a `fn` parameter goes to a copy of the callee named `NAME@cK=CODE`, where the parameter's `icall` is a direct call
   that is inlined at any size. The object is still passed because the closure's body reads the values it copied from
   it. A copy hands the parameter on to other kernels the same way. The pass acts only when a lane type is among the
   values of the kernel or the closure (the struct name `U8x32` and its siblings, or `Vec4`), so every other program
   compiles to the same executable as before (compared byte for byte on `examples/`, `tools/perfbench/` and
   `tests/native/run/`). The 200-instruction rule is in `inline_wide.ail` (`LANE_LIMIT`). The test
   `tests/native/run/inline_lane_closure.ail` uses a struct named `U8x32` until PR 2 makes the real type lowerable.
   `ail explain --lanes` is rule std.lane.13 (`compiler/mir/lane_report.ail`, dispatched in `compiler/main.ail`;
   amendment of this ADR, no new ADR, 2026-11-29): it lists each lane value that stayed a struct with the reason.
6. **Ranges** are not required: the saturating and wrapping definitions are total. #1639 later supplies facts that
   let the compiler pick `vpmaddubsw` for `dot4_u8i8` or narrower lanes; this ADR gives it the hook (rule 4), not the
   analysis.
7. **Targets:** x86-64-v3 AVX2 needs no check (ADR 0005); VNNI is a dispatch level. ARM64: NEON, 32-byte values are
   two 16-byte values (`split` at the same place as `vec4.ail`), `sdot`/`usdot` a dispatch level (ADR 0006). Lockstep
   (ADR 0008): nothing lands for one ISA alone.

## Testing

Each operation is run against its AIL body on random and extreme inputs (every byte value for table and shift
operations) on x86-64, and on ARM64 under qemu; Mac timings come with the gate. The proof kernels (Q4_0, MLX 4-bit,
Q8_0, Q4_K, with `dot_u4i8` as the fixed reference) must give the same ints as a scalar loop and run at or above
15 GMAC/s a core on x86-64 (the #1629 target).

## Rejected alternatives

- **Form 2, `dot_blocks(shape, ...)`.** Less language surface, but a new format means new runtime code, and the
  checker cannot reason about a description the runtime interprets.
- **New core types `u8x16` and so on.** A change to spec chapter 4, the checker and every tool for what a std module
  can carry; reversible later by making the std types aliases.
- **One generic `Lanes[T, N]`.** Needs const generics, which are not designed.
- **Trapping lane arithmetic.** Needs an overflow mask per operation (ADR 1145); kernels would not use it.
- **Requiring range proofs for `madd_u8i8`.** Would make form 1 wait for #1639; the saturating definition is exact
  and total.

## Dot instructions for `ldot4` (lane E)

`ldot4` has up to three forms, chosen when the program runs. Each is bit for bit the AIL body (wrapped 32-bit sums).
- **x86-64:** `vpdpbusd` (AVX-VNNI, VEX) where CPUID leaf 7 sub-leaf 1 eax bit 4 is set, else the widening form. The
  site tests the global slot 70 (`LANE_ISA`: 0 unprobed, 1 VNNI, 2 none) and, on 0, runs CPUID once with the
  registers it uses saved, so no vector or integer register changes and no startup code runs for programs without lanes.
- **ARM64 Linux:** the same slot (0 unprobed, 1 `usdot`, 2 `sdot`, 3 none), filled from `ID_AA64ISAR1_EL1` bits 55:52
  (FEAT_I8MM) and `ID_AA64ISAR0_EL1` bits 47:44 (FEAT_DotProd), which the kernel emulates for EL0.
- **ARM64 macOS:** `sdot` always (every Apple Silicon core has DotProd; M1 has no I8MM, and macOS cannot read the ID registers).
- **ARM64 Windows:** the widening form.
- `sdot` is signed by signed, so the unsigned operand is flipped (`a ^ 0x80`) and `128 * sum(b)` is taken back as
  `sdot(0x80 bytes, b)`: `acc - sdot(m, b) + sdot(a ^ m, b)`, exact modulo 2^32.
Tested: `tests/native/run/lane_wide.ail` (140 cases) on the cloud Xeon (has AVX-VNNI), under qemu x86-64 and under qemu
aarch64 with `max` (usdot) and `neoverse-n1` (sdot). Not run: Mac, Windows, and a Linux ARM64 CPU with neither extension.

## PR plan

1. `docs/spec/std-lane.md` and `std/lane` with the scalar AIL definitions of the 32-byte family (`U8x32`, `I8x32`,
   `I16x16`, `I32x8`) and the tests against hand-written loops; the 16-byte types and `F32x8` come with PR 3 and 4.
   The module is registered; no lowering changes.
2. Compiler: lane struct values become MIR vector values; x86-64 AVX2 for memory, bitwise, shifts, `tbl`, add.
3. ARM64 NEON for the same, 32 bytes as two 16.
4. Widening products, `dot4_u8i8`, conversions and reductions, both ISAs.
5. The inlining rule and `ail explain --lanes`.
6. VNNI and `sdot`/`usdot` dispatch; hook for #1639.
7. Proof kernels for Q4_0, MLX 4-bit, Q8_0, Q4_K and the benchmark table.

## Amendment 2026-11-30: byte ranges choose `vpmaddubsw` (#1639)

`compiler/mir/laneranges.ail` finds the largest byte the unsigned operand of an `ldot4` can hold, from how the vector
was made (constants, `bit_and`, `bit_or`, `bit_xor`, an 8-bit `shr`, `tbl`); at 127 or less it sets the op's `imm` to 1.
The x86-64 form without VNNI then runs `vpmaddubsw` and `vpmaddwd` (a pair of products is at most 2 * 127 * 128) in
place of widening each byte: 0.052 ns a multiply-add against 0.105 on the cloud Xeon with the VNNI forms switched off
for the test. The bits are the same. VNNI and the ARM64 forms are unchanged. Rejected: a range fact for the signed
operand (`x_lim`): the unsigned bound alone is enough and needs no fact about memory. Not done: ranges through block
parameters (a loop-carried unsigned vector) and `lmaddubs` itself, which is saturating by definition.

## Amendment 2026-11-30 (2): a run-time sign-bit check for the other `ldot4` sites

Masks built from a list at run time (`from_list`, as the Q4_0 and MLX 4-bit kernels do) cannot be folded: there is no
compile-time evaluator for a list, and adding one for this is not worth the code. Where `imm` is 0 the x86-64 form
without VNNI now takes `vpmovmskb` of the unsigned operand; if no sign bit is set (no byte above 127) it runs the
`vpmaddubsw` form, else the widening form. One compare and a predictable branch; the answer is the same either way.
Cloud x86, VNNI forced off, `tests/lanes/bench.ail 1536 40`: `q40_rows8` 5.68 to 6.56 GMAC/s, `mlx_rows8` 17.06 to
18.79, `mlx_rows` 11.46 to 12.43, `q4k_rows` 6.77 to 7.28; `vpmaddubsw` sites in the benchmark binary 126 to 180.
Rejected: a compile-time list evaluator (cost above). VNNI and ARM64 are unchanged.

## Amendment 2026-12-01: `from_words`, constants the compiler can hoist

A mask built with `from_list` from a run-time list (`nib_mask` of the Q4_0 and Q4_K kernels) is rebuilt on every use: four
loads and the inserts to a vector, inside the loop, because the list's words are memory the optimiser cannot prove unchanged
across the loop's calls. Replacing it by a value with literal words took `q40_rows8` from 5.6 to 8.2 GMAC/s a core on the cloud
Xeon (1,536 rows of 1,536 columns, exact results kept). `T.from_words(w0, w1, w2, w3)` (std.lane.17) gives a program that
value without a list; the kernels of `tests/lanes` use it for the nibble masks. Rejected: folding `from_list` of a comprehension
(a compile-time evaluator for lists was rejected above, and the literal words are as short to write); a new MIR operation for
lane constants (`lpack` of constants is hoisted like any constant).
