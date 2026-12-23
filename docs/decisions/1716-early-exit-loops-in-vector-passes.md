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

## Measured (cloud Xeon 2.1 GHz, one thread; real hosts pending)

| lzr 12 MB | time | instructions |
|---|---:|---:|
| before | 2.14 s | 12.82 G |
| after | 1.61 s | 15.06 G |
| lzr.c, gcc -O2 | 2.09 s | |
| lzr.c with the compare written by hand (AVX2) | 1.44 s | |

lzr executes 17% more instructions and is 25% faster: a match of five elements now costs the set-up of a pass
instead of two scalar turns, and loses the mispredicted exit of a short counted run. Instruction counts are the
wrong proxy here; the real hosts decide (`tools/native-vexit/bench.sh` prints both on a host).

`tools/perfbench/micro/early_exit.ail`, ns a call by elements before the stop, before / after:

| run | find `u8` | match `u8` | find `int` | match `int` | find `i32` | find `char` |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 3.4 / 3.5 | 5.5 / 5.2 | 6.0 / 5.6 | 6.0 / 7.1 | 7.2 / 7.3 | 5.0 / 5.5 |
| 4 | 15.3 / 12.1 | 16.8 / 15.6 | 18.6 / 16.9 | 17.4 / 16.7 | 18.8 / 18.3 | 17.7 / 16.3 |
| 16 | 17.5 / 6.1 | 18.9 / 9.5 | 21.3 / 18.0 | 21.8 / 18.0 | 22.8 / 15.7 | 19.4 / 15.2 |
| 64 | 30.4 / 6.7 | 30.0 / 10.0 | 36.1 / 17.0 | 35.3 / 21.8 | 38.2 / 16.5 | 35.1 / 19.0 |
| 4096 | 2243 / 98 | 1507 / 112 | 2111 / 746 | 1679 / 1051 | 2125 / 449 | 2126 / 963 |

Of the other 35 perfbench programs, 34 build to the same binary and one (regex_scan) differs by 802 instructions
in 2.4 G. Outputs are the same everywhere.

## Rejected alternatives

- **Exits taken from the vector loop** (compute the result from the mask, skip the scalar re-test): saves one
  scalar turn a loop, and makes every exit value, later check and trap something the vector code must reproduce.
  The C model showed no measurable cost for re-entering (1.49 s against 1.44 s, inside the noise of the host).
- **Vector passes first, no scalar turns**: 4 ns slower on runs of one or two elements (C model), which is the
  common case for a search that usually stops at once.
- **Advance by the count each pass**: the next pass's loads then wait for this pass's compare (16 cycles a
  pass; long runs were 2.5 to 4.5x slower than scalar on 8-byte elements). The count is used only on the way out.
- **Aligned passes that may read past the end of the list inside the page** (as C libraries do): reads outside
  the object. Rejected outright; a pass never starts unless all `W` elements are in the list.
- **A runtime call (`rt.find_byte`, `rt.match_len`)**: a call costs more than the three-turn runs that dominate
  lzr, and each shape would need its own function.
- **Float elements**: `==` on floats is not a compare of bits (`-0.0`, NaN). Left scalar.

## Known gaps

- `bytes` indexing (`b[i]` on `bytes`, a different load) and `or` chains (`c == ' ' or c == '\t'`) stay scalar.
- An index made with a checked add (`xs[a + k]` where the add can overflow) keeps the loop scalar.
- ARM64 is tested for results under qemu; its speed, 8-byte elements above all (two elements a compare), is
  not measured yet.
