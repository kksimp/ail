# Standard library: `std.lane`

Chapter key: `std`

> **Status:** Drafted, experimental (ADR 1332, ADR 1305). Written in AIL (`std/lane/lane.ail`). The AIL bodies are the
> definitions; on x86-64 and ARM64 the compiler keeps a lane value in a vector register where it can (`std.lane.12`),
> and `ail explain --lanes FILE` reports the ones it could not (`std.lane.13`).

Fixed-width values of 32 bytes for packed-weight kernels. Every function is pure (`eff.infer.1`) and needs no
capability. The AIL body of each operation is its definition: every target gives the same bits, whether an operation
runs as its body or as a vector instruction.

## The module

**std.lane.1** — `lane` is in scope without `use` (`std.use.4`); `use std.lane` stays valid. The types are
`U8x32` (32 unsigned bytes), `I8x32` (32 signed bytes), `I16x16` (16 signed 16-bit lanes) and `I32x8` (8 signed
32-bit lanes). Each is a struct of four 64-bit words; lane `i` of `bits` bits is bits `(i * bits) % 64` upward of word
`i * bits / 64` (little-endian). A lane value is a value: `t := s` is an independent copy. *(ADR 1332)*

**std.lane.2** — `T.from_list(xs List[int])` takes one number per lane, each in the lane type's range, else traps;
`to_list()` gives the lanes as `int`, signed for `I*` types; `get(i)` is lane `i` (traps outside the type's
lanes); `T.splat(v)` is `v` in every lane (`U8x32`, `I8x32`, `I16x16`, `I32x8`). *(ADR 1332)*

**std.lane.3** — `U8x32.load(b bytes, at int)` and `I8x32.load` read the 32 bytes of `b` from `at`, in place; a read
that is not wholly inside `b` traps. `U8x32.bcast16(b, at)` reads 16 bytes into both halves.
`push_to(mut out List[u8])` appends the 32 bytes. *(ADR 1332)*

**std.lane.4** — `bit_and`, `bit_or` and `bit_xor` of two `U8x32` are bytewise. `shl(n)` and `shr(n)` of a `U8x32`
shift each byte (`n` 0 to 7; bits shifted out are lost; `shr` is logical). `shl16`, `shr16`, `shl32`, `shr32`,
`shl64` and `shr64` shift each little-endian 16-, 32- or 64-bit lane of the bytes (`n` below the lane width,
logical). `shl(n)` and `shr(n)` of an `I16x16` or `I32x8` shift each lane left (high bits lost) or right
(arithmetic); `n` is below the lane width. A shift count outside its range, negative or at least the lane width, traps at the call on every
target (`contract.req.1`): no result is defined for it, so the CPUs' own answers, which differ, are never seen. `n` may be a literal or any
`int`: a literal is the immediate form of the instruction, and any other count is tested and then shifts every lane with one instruction
(`vpsllw`, `vpsraw` and the like with the count in a register; ARM64 `ushl` and `sshl`), with a mask after it for 8-bit lanes. *(ADR 1332, ADR 1674)*

**std.lane.5** — `table.tbl(idx U8x32) U8x32`: byte `i` is 0 when byte `i` of `idx` is 128 or more, and otherwise
the byte of `table` at `idx[i] & 15` within the 16-byte half that holds `i` (each half of `table` is one table).
*(ADR 1332)*

**std.lane.6** — `wrapping_add` (every type) keeps the low bits of the sum of each lane pair; `sat_add` (`U8x32`,
`I8x32`, `I16x16`) stops at the lane type's range. No lane operation traps on overflow. *(ADR 1332)*

**std.lane.7** — `widen(half)` of a `U8x32` or `I8x32` (`half` 0 or 1, else traps) is an `I16x16` of bytes 0 to 15
or 16 to 31, each as its number. *(ADR 1332)*

**std.lane.8** — `a.madd_u8i8(b)` (`a` a `U8x32`, `b` an `I8x32`) is an `I16x16` whose lane `k` is
`a[2k] * b[2k] + a[2k+1] * b[2k+1]` saturated to the `i16` range (`vpmaddubsw`). A pair can exceed the range
(2 * 255 * 127), so the saturation is part of the definition. *(ADR 1332)*

**std.lane.9** — `a.madd_i16(b)` (two `I16x16`) is an `I32x8` whose lane `k` is `a[2k] * b[2k] + a[2k+1] * b[2k+1]`,
exact except that the sum `2^31` (from `-32768 * -32768` twice) wraps to `-2^31` (`vpmaddwd`). *(ADR 1332)*

**std.lane.10** — `a.dot4_u8i8(b, acc)` (`a` a `U8x32`, `b` an `I8x32`, `acc` an `I32x8`) is an `I32x8` whose lane
`j` is `acc[j]` plus the exact sum of `a[4j+t] * b[4j+t]` for `t` 0 to 3, wrapped as an `i32` lane (`vpdpbusd`,
`usdot`). The products never saturate. On x86-64 without AVX-VNNI, when the compiler can see that no byte of `a` is
above 127 (`a` is a splat or pack of constants, a `bit_and` with such a value, an 8-bit `shr`, a `bit_or` or `bit_xor` of
such values, or a `tbl` of such a table), the pair sums come from `vpmaddubsw` (a pair of products is at most 32512 in
size) and `vpmaddwd`, 2.0 times faster than widening every byte; the result is the same bits. For any other `a` the same CPU checks the sign bits of `a` at run time and takes the
`vpmaddubsw` form when none is set, else the widening form. *(ADR 1332, #1639)*

**std.lane.11** — `I32x8.sum()` is the `int` sum of the eight lanes. `lane.hsum8(a, b, c, d, e, f, g, h)`, eight `I32x8`, is the `I32x8` whose lane `j` is the sum of the lanes of the `j`th argument,
wrapped as an `i32` lane. *(ADR 1332)*

**std.lane.12** — A lane value that is not kept in a vector register (stored in a list, passed to a function that is
not inlined, or on a target without a lowering) is the struct of std.lane.1 and every operation on it is correct; it
is slower. *(ADR 1332)*

**std.lane.13** — `ail explain --lanes FILE` prints, for the program as the optimiser leaves it, each function that
still has a lane value as a struct: one that takes or returns one and stays a call, with the reason (a loop, a cycle
of calls, a call of a function value no copy was made for, more than 200 instructions, `main`, an address taken, the
caller's call budget); and each lane struct object that was built and kept, with how it escapes (stored in a list or a
struct, passed to a call that stayed a call, returned, or carried across a join). With none it prints that every lane
value is in a vector register. It changes no code; the exit status is 0, or 1 when the program does not lower. *(ADR 1332)*

**std.lane.14** — *(experimental)* Mutable lists. `I16x16.load_ints(xs List[int], at)` and `I32x8.load_ints` read 16 or 8
numbers from `at`, each in the lane type's range, else trap; `v.store_ints(mut xs List[int], at)` writes the lanes as
numbers. `I16x16.load_u8(xs List[u8], at)` reads 32 bytes as 16 little-endian lanes and `v.store_u8(mut xs List[u8], at)`
writes them. A range not wholly inside the list traps. A weight row that is updated in place per bit uses these.
*(ADR 1387)*

**std.lane.15** — *(experimental)* `a.mulhi(b)` (two `I16x16`) is the lane-wise `(a * b) >> 16`, arithmetic, the high half of
the 32-bit product (`vpmulhw`). `a.mulhrs(b)` is `(a * b + 16384) >> 15` (`vpmulhrsw`), its low 16 bits: -32768 by -32768 gives -32768. `wrapping_sub` keeps the low
16 bits of each difference and `sat_sub` stops at the `i16` range (`I16x16`, and `I32x8` for the `i32` range). With
`wrapping_add` and `sat_add` (`std.lane.6`) they give the mixer update `w += (x * err) >> 16`. *(ADR 1387)*

**std.lane.16** — *(experimental)* `wrapping_mul` of two `I16x16` (`vpmullw`) or two `I32x8` (`vpmulld`) keeps the low
bits of each lane's product. `I32x8.wrapping_sub` and `sat_sub` are as `std.lane.15`. No lane operation traps on
overflow (`std.lane.6`). Like every body in `std.lane` these are definitions in AIL, and the native compiler lowers `mulhi`,
`wrapping_sub`, `sat_sub` (`I16x16`) and `wrapping_mul` to one instruction (`vpmulhw`, `vpsubw`, `vpsubd`, `vpsubsw`, `vpmullw`,
`vpmulld`; on ARM64 `sub`, `sqsub`, `mul` and `smull`/`smull2` with `uzp2`), `mulhrs` too (`vpmulhrsw`; on ARM64 `smull`/`smull2` with `rshrn`), and `I16x16.load_u8` and `store_u8` to one 32-byte
load or store after a bounds test (a range not wholly inside the list traps, `std.lane.14`). The forms not listed (`load_ints`, `store_ints`, `I32x8.sat_sub`) stay calls of their AIL bodies and are slower (`std.lane.12`). Every result is the
bits of the AIL body. *(ADR 1387, ADR 1403)*

```ail rules=std.lane.14,std.lane.15,std.lane.16
fn main()
    mut w := [100, -200, 300, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
    x := lane.I16x16.splat(-20000)
    err := lane.I16x16.splat(3000)
    row := lane.I16x16.load_ints(w, 0)
    row.wrapping_add(x.mulhi(err)).store_ints(mut w, 0)
    print(w[0])                                         # -816: 100 + (-20000 * 3000 >> 16)
    print(lane.I32x8.splat(70000).wrapping_mul(lane.I32x8.splat(70000)).get(0))   # 605032704
```

**std.lane.17** — *(experimental)* `T.from_words(w0, w1, w2, w3)` of `U8x32`, `I8x32`, `I16x16` and `I32x8` builds the value
from its four 64-bit words (`std.lane.1`): lane `i` of `bits` bits is bits `(i * bits) % 64` upward of word `i * bits / 64`, so
`U8x32.from_words(0x0f0f0f0f0f0f0f0f, 0x0f0f0f0f0f0f0f0f, 0, 0)` is 16 bytes of `0x0f` and 16 of 0. It takes any four `int`s and
never traps. With literal words the value is a constant that the compiler builds once, outside the loop that uses it; the same
value from `from_list` (a list built at run time) is rebuilt from the list's four words on every use, which costs a loop of
quantized rows about a third of its speed (Q4_0 rows of 1,536 columns, x86-64: 5.6 against 8.2 GMAC/s). The result is the bits
`from_list` would give. *(ADR 1332 amendment 2026-12-01)*

```ail rules=std.lane.17
fn main()
    lo := lane.U8x32.from_words(0x0f0f0f0f0f0f0f0f, 0x0f0f0f0f0f0f0f0f, 0, 0)
    print("{lo.get(0)} {lo.get(15)} {lo.get(16)}")       # 15 15 0
    w := lane.I16x16.from_words(-1, 0, 0x0001000200030004, 0)
    print("{w.get(0)} {w.get(1)} {w.get(8)} {w.get(11)}") # -1 -1 4 1
```

**std.lane.18** — *(experimental)* `a.min(b)` and `a.max(b)` of two `I16x16` or two `I32x8` are the lane-wise signed minimum and
maximum; `a.abs()` is the lane-wise absolute value, with the lowest number (`-32768`, `-2^31`) its own absolute value, as the low
bits of the exact one. The native compiler lowers each to one instruction (`vpminsw`, `vpmaxsw`, `vpabsw` and the `d` forms; ARM64
`smin`, `smax`, `abs`). *(ADR 1490)*

**std.lane.19** — *(experimental)* `I32x8.load_i32(xs List[i32], at)` reads the 8 elements of `xs` from `at` and `v.store_i32(mut xs
List[i32], at)` writes the lanes there; a range not wholly inside the list traps. Natively each is one 32-byte load or store after the
bounds test. *(ADR 1490)*

```ail tool=run,FILE expect=4 rules=std.lane.18,std.lane.19
fn main()
    mut xs := [(i - 4).to_i32() for i in 0..8]
    v := lane.I32x8.load_i32(xs, 0)
    v.abs().min(lane.I32x8.splat(3)).max(lane.I32x8.splat(1)).store_i32(mut xs, 0)
    print(xs[0].to_int() + xs[4].to_int())
```

**std.lane.20** — *(experimental)* Narrowing and moves across the halves. `a.narrow_u8(b)` and `a.narrow_i8(b)` of two `I16x16` are the
`U8x32` and the `I8x32` whose lanes 0 to 15 are the lanes of `a` and 16 to 31 those of `b`, each stopped at the range of the narrower type;
`a.narrow_i16(b)` of two `I32x8` is the `I16x16` with `a` in lanes 0 to 7 and `b` in 8 to 15. So `v.widen(0).narrow_u8(v.widen(1))` is `v`
(`vpackuswb`, `vpacksswb`, `vpackssdw`, which work within each half, and then `vpermq`; ARM64 `sqxtun`, `sqxtn`).
`v.permute64(p0, p1, p2, p3)` of a `U8x32` is the four 64-bit words `p0`, `p1`, `p2` and `p3` of `v` in that order (`vpermq`).
`a.pick128(b, lo, hi)` of two `U8x32` has half `lo` as its bytes 0 to 15 and half `hi` as its bytes 16 to 31, where 0 and 1 are the low and
high half of `a` and 2 and 3 those of `b` (`vperm2i128`). Each number is 0 to 3, else the call traps (`contract.req.1`). With literal numbers
the native compiler makes the one or two instructions named; with any other number it calls the AIL body, which is slower. *(ADR 1674)*

**std.lane.21** — *(experimental)* `as_u8x32()`, `as_i8x32()`, `as_i16x16()` and `as_i32x8()`, on each of the other three lane types, are
the same 32 bytes as that type (`std.lane.1`): lane `i` of the result is what its bytes, little-endian, say. No lane is converted, unlike
`widen` and the narrows, nothing traps, and in a vector register no instruction runs. *(ADR 1674)*

```ail tool=run,FILE rules=std.lane.4,std.lane.20,std.lane.21
fn half(v lane.I16x16, by int) lane.I16x16
    v.shr(by)

fn main()
    v := lane.I16x16.splat(1000)
    print(half(v, 2).get(0))                             # 250
    n := v.narrow_u8(half(v, 4))
    print("{n.get(0)} {n.get(16)}")                      # 255 62
    w := lane.U8x32.from_words(1, 2, 3, 4).permute64(3, 2, 1, 0)
    print("{w.get(0)} {w.pick128(w, 1, 0).get(0)}")      # 4 2
    print(lane.U8x32.splat(1).as_i16x16().get(0))        # 257
```

## Examples

```ail
fn main()
    w := lane.U8x32.splat(255)
    x := lane.I8x32.splat(127)
    print(w.madd_u8i8(x).get(0))                       # 32767, a saturated pair (std.lane.8)
    sums := w.dot4_u8i8(x, lane.I32x8.splat(1))
    print(sums.sum())                                  # 8 * (1 + 4 * 255 * 127) (std.lane.10)
```
