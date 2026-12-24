# ADR 1716: Search and compare loops run in vector passes

- Status: Accepted
- Date: 2026-12-23
- Decided by: AI (delegated, ADR 0076)

## Context

A loop that leaves at the first element failing a test (find a value, length of a match, first difference) ran one
element a turn. The vector passes of native.vec.1 to 14 take only loops whose trip count is known on entry. The
compressor benchmark `tools/perfbench/big/lzr.ail` spends its time in such a loop and ran at 1.10x gcc
(beat-C plan, slice S4, which named this as the next step).

Ceiling first, in C (cloud Xeon, 2.1 GHz): lzr 2.05 s with the scalar loop, 1.44 s with three scalar turns and
then 32-byte compares, 2.13 s when the vector compare only says "all equal" and the scalar loop finds the place
(lzr's matches are 3 to 10 elements long). So the stopping place has to come from the compare.

## Decision

native.vec.15. A loop is taken when it is a chain of limit tests `p + a < b`, kept range tests on `p + a`, and
`==` / `!=` tests on unchecked integer list loads at `p + a`, with `p` stepping by 1 and nothing else in it. In
front of it the compiler puts:

1. three scalar copies of one turn;
2. a vector loop: while `p + W - 1` is below every limit (`W` elements are 32 bytes), one `prim vrun` per element
   test gives the number of elements that pass before the first that fails. All `W`: go on at `p + W`. Fewer: leave
   with `p` plus that number.

Then the loop as written runs from that `p`. The vector loop has no exit of the program's own: the element that
stops the loop is tested again by the scalar code, so results, exits and traps are the scalar loop's, and a
vector pass only has to be right when it says "all pass".

Reads past the stop are safe because a pass starts only while `p + W - 1` is below every limit and range test,
and the loads of the loop are in bounds wherever those pass, whatever the elements hold. No read leaves the
list's elements.

x86-64: `vpcmpeq{b,w,d,q}` against memory, `vpmovmskb`, `tzcnt`. ARM64: two 16-byte halves, `cmeq`, `shrn #4`,
`rbit` + `clz`. The pass (`compiler/mir/vecexit.ail`) is target-independent and runs last, after the stop points
are placed. `AIL_OPT_OFF=vexit` turns it off.

## Measured

lzr 12 MB, one thread:

| host | before | after | |
|---|---:|---:|---|
| Ryzen 9 5900X (WSL2), medians of 7, three runs | 1.19 s | 1.03 s | 13% faster |
| cloud Xeon 2.1 GHz | 2.16 s | 1.65 s | 12.82 G -> 15.06 G instructions; gcc -O2 lzr.c 2.09 s |
| Apple M2 (load 3 to 5 while it ran), medians of 7 | 1.17 s | 1.01 s | 14% faster; gcc -O2 lzr.c 1.11 s |

lzr executes 17% more instructions and is faster: a match of five elements now costs the set-up of a pass
instead of two scalar turns, and loses the mispredicted exit of a short counted run. Instruction counts are the
wrong proxy here. `tools/native-vexit/bench.sh` prints both tables on a host.

`tools/perfbench/micro/early_exit.ail` on the Ryzen, ns a call by elements before the stop, before / after:

| run | find `u8` | match `u8` | find `int` | match `int` | find `i32` | find `char` |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.7 / 1.7 | 2.1 / 2.4 | 1.7 / 1.8 | 2.1 / 2.2 | 1.5 / 1.7 | 1.5 / 1.7 |
| 2 | 3.4 / 3.2 | 3.8 / 4.2 | 3.5 / 3.5 | 3.9 / 4.1 | 3.5 / 3.5 | 3.3 / 3.5 |
| 4 | 6.1 / 5.9 | 6.4 / 7.0 | 6.1 / 6.5 | 6.8 / 7.3 | 6.1 / 6.4 | 6.0 / 6.2 |
| 8 | 6.8 / 5.2 | 7.4 / 5.8 | 6.9 / 7.0 | 7.6 / 8.0 | 7.1 / 5.3 | 6.9 / 6.6 |
| 16 | 8.0 / 4.8 | 8.1 / 5.4 | 8.2 / 7.6 | 8.3 / 8.5 | 8.5 / 5.5 | 8.2 / 6.9 |
| 64 | 18.2 / 5.2 | 17.0 / 5.8 | 18.5 / 11.9 | 16.6 / 12.6 | 18.6 / 7.1 | 18.7 / 11.3 |
| 256 | 57.9 / 7.4 | 53.5 / 8.2 | 58.0 / 34.1 | 49.7 / 32.5 | 58.0 / 19.7 | 58.4 / 33.1 |
| 4096 | 1348 / 76 | 1235 / 79 | 1355 / 723 | 1138 / 614 | 1345 / 360 | 1368 / 705 |

A stop at the first element costs 0 to 1 more instruction a call for a find and 3 for a match (callgrind);
the rows up to 4 are within 0.6 ns. Whole lists of 1 to 33 bytes (equal, differing at the first byte, value
absent) show no slower row in the cloud. Of the other 35 perfbench programs, 34 build to the same binary and
one (regex_scan) differs by 802 instructions in 2.4 G. Outputs are the same everywhere. The compiler built with
the pass is 0.18% larger and no slower.

The same micro benchmark on the M2 (a pass is two 16-byte halves there), before / after:

| run | find `u8` | match `u8` | find `int` | match `int` | find `i32` | find `char` |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 2.3 / 2.2 | 2.5 / 2.7 | 2.2 / 2.2 | 2.6 / 2.7 | 1.7 / 1.9 | 1.8 / 1.9 |
| 4 | 7.2 / 7.7 | 8.6 / 9.5 | 6.7 / 7.8 | 8.7 / 9.5 | 6.4 / 7.3 | 6.5 / 7.6 |
| 16 | 9.4 / 7.8 | 10.7 / 8.4 | 8.8 / 12.0 | 10.2 / 13.7 | 8.7 / 9.3 | 9.1 / 10.6 |
| 64 | 17.5 / 9.6 | 18.6 / 10.4 | 16.1 / 18.0 | 19.0 / 21.0 | 16.1 / 12.5 | 15.6 / 18.5 |
| 256 | 50.8 / 12.3 | 61.1 / 13.6 | 50.0 / 47.2 | 60.4 / 55.7 | 50.5 / 29.0 | 48.6 / 47.4 |
| 4096 | 967 / 150 | 1633 / 190 | 1045 / 922 | 1604 / 1110 | 990 / 452 | 980 / 899 |

Bytes gain from 8 elements on, as on x86-64. For 8-byte elements a 16-byte half holds two, and the micro
benchmark is slower between 4 and 64 elements (up to 3.5 ns a call at 16) and ahead only on long runs; lzr,
whose match loop compares 8-byte elements in runs of 3 to 10, is still 14% faster on the same machine, so the
pass stays on for them (see the rejected alternative below).

## Rejected alternatives

- **No passes over 8-byte elements on ARM64** (two elements a half): removes the micro benchmark's slower rows
  on the M2 and with them lzr's 14% there, the one whole program measured. Kept on; to look at again with a
  second program that searches `List[int]`.

- **Exits taken from the vector loop** (compute the result from the mask, skip the scalar re-test): saves one
  scalar turn a loop, and makes every exit value, later check and trap something the vector code must reproduce.
  The C model showed no measurable cost for re-entering (1.49 s against 1.44 s, inside the noise of the host).
- **Vector passes first, no scalar turns**: 4 ns slower on runs of one or two elements (C model), which is the
  common case for a search that usually stops at once.
- **More scalar turns before a compare of two 8-byte ranges** (a pass holds only four such elements): five
  turns take lzr from 1.60 s to 1.82 s and eight to 2.04 s, the time without the passes (lzr's match loop is
  this shape, with runs of 3 to 10). Three stay, at a cost of 0.2 to 0.5 ns at runs of 4 to 16 on a Ryzen 5900X.
- **Advance by the count each pass**: the next pass's loads then wait for this pass's compare (16 cycles a
  pass; long runs were 2.5 to 4.5x slower than scalar on 8-byte elements). The count is used only on the way out.
- **Aligned passes that may read past the end of the list inside the page** (as C libraries do): reads outside
  the object. Rejected outright; a pass never starts unless all `W` elements are in the list.
- **A runtime call (`rt.find_byte`, `rt.match_len`)**: a call costs more than the three-turn runs that dominate
  lzr, and each shape would need its own function.
- **Copies of a turn that leave through the loop's header** when a block after the loop reads a loop value
  directly: the header tests the stopping element again, 6 to 11 instructions on a search that stops at once
  (0.6 to 2 ns on the Ryzen). Such values are made parameters of the exit instead (`vx_close`).
- **Float elements**: `==` on floats is not a compare of bits (`-0.0`, NaN). Left scalar.

## Known gaps

- `bytes` indexing (`b[i]` on `bytes`, a different load) and `or` chains (`c == ' ' or c == '\t'`) stay scalar.
- An index made with a checked add (`xs[a + k]` where the add can overflow) keeps the loop scalar.
- ARM64: short searches over 8-byte elements are slower in the micro benchmark on an M2 (table above) while
  lzr gains; measured on a loaded machine, once.
