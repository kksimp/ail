# 1793. A list read out of a struct that a call has just made is taken, not copied

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** none new. It changes no behaviour, only which copies are made; it relies on `own.val.1` (values are independent)
- **Follows:** [ADR 1416](1416-own-argument-bodies.md) (a list argument that is only copied) and [ADR 1482](1482-list-fields-in-place.md) (list fields kept in place)

## Context

A function that returns several lists returns a struct, and the caller takes it apart:

```ail fragment
struct Spec
    re List[float]
    im List[float]

fn rfft(x List[float]) Spec
    Spec(re: x, im: [0.0 for _ in x])

fn irfft(s Spec) List[float]
    [s.re[k] - s.im[k] for k in 0..s.re.len()]

fn filtered(x List[float], gains List[float]) List[float]
    sp := rfft(x)
    mut re := sp.re
    mut im := sp.im
    for k in 0..re.len()
        re[k] = re[k] * gains[k]
        im[k] = im[k] * gains[k]
    irfft(Spec(re: re, im: im))
```

`mut re := sp.re` copies the list, because `re` and `sp.re` must stay independent (own.val.1). Here nobody reads
`sp.re` again, so the copy's source is thrown away untouched. In Lyric Studio's filter sweep these copies were
almost 4% of all instructions (callgrind, one core): every block of the short-time transform copied both halves of its
spectrum in `std.audio.fft.rfft_at`, again in the application's wrapper, and again where the filter binds them.

## Decision

A MIR pass, `compiler/mir/ownfield.ail`, runs with the other ownership passes before inlining. For a struct `s`
that is the result of a user function it follows every use. A copy of one of its list fields is replaced when
(the file's header has the exact rules):

1. every use of `s` is one the pass understands: reads and stores of fields, list and struct copies, `len`,
   `get`, `set` or `data` of a list field, and arguments of user functions, which keep nothing of an argument;
2. no instruction reads the field's own words or works on it in place (what such a read gives could be used
   after the copy);
3. the copy runs at most once for each `s`: a copy in a loop over one struct stays a copy;
4. nothing that can run after the copy, before `s` is made again, uses that field or the whole of `s`.

The runtime's `listmove_take` makes a new list object with the field's length, room and element block, and the
field gives up the block and is left empty, whether the struct keeps the list's words in place (mem.layout.7)
or points to a list object. Two headers with one block would have the collector mark it for the length the
field had (the fault of #2831). The store that clears the block's address goes through the low-pause barrier
(mem.gc.11). The new list counts as one nobody else holds, as the copy did, so loops over it are still made
into vector code (`alias_makes`).

Uses before the copy do not prevent it: `mut w := work_for(p)`, `transform(p, mut w)`, then
`Spectrum(re: w.outr, im: w.outi)` takes both lists.

`AIL_OPT_OFF=ownfield` turns the pass off. `AIL_OWNFIELD_REPORT=1` prints each copy it replaces and, for each
copy out of a call's result that it keeps, the reason.

## Measured

Linux x86-64, cloud container, callgrind with one core unless said.

- Lyric Studio (main 66324b0): 44 copies replaced. `studio fx song ... filter_sweep` over 120 s of stereo audio:
  1,790 M instructions without the pass, 1,720 M with it (-3.9%); instructions inside `rt.list_copy` 163 M to
  116 M. The outputs of seven `studio fx` commands are byte for byte the same with the pass on and off.
- The compiler: 23 copies replaced; it reaches its fixed point, and its own build time is unchanged within noise.
- Every program under `tests/native/run`, `tests/cases` and `examples` in which the pass replaces a copy prints
  the same with the pass on and off.

## Rejected alternatives

- **Use the field's own list in place of the copy** (its address where the words are kept in the struct, the
  list object where the field points to one). For words kept in place the list would be a pointer into the
  middle of the struct's object: a list of lists stores list addresses in the heap, and the dead struct's other
  fields would stay alive as long as the list. For both, the alias analysis no longer sees a list nobody else
  holds, and the filter's loop lost its vector code (+11% instructions in that function). A 24-byte list
  object costs less.
- **Leave the field's words as they are after the take.** Nothing reads them, but the collector can still reach
  the struct through a stale word, and then two headers describe one block (#2831).
- **Structs built in the function itself** (`mut w := Work(...)`), **parameters at their last use, and maps or
  nested structs.** Each needs its own proof that nobody else holds the value. Left for later changes; the
  report's reasons show where they would pay.
- **Doing it at lowering**, where the source is still a tree. The rules need "nothing can run afterwards", which
  is a question about paths; the MIR has the blocks.
