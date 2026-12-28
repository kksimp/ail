# 1797. A struct argument made for one call hands its lists to the function that copies them out

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** own.val.1 (no new rule: no program prints anything else)
- **Builds on:** [ADR 1793](1793-lists-taken-out-of-a-struct.md) (lists taken out of a call's result) and
  [ADR 1784](1784-own-struct-arguments.md) (a struct argument taken whole)

## Context

A function that takes a struct apart copies each list it keeps, because the caller may read the struct again:

```ail fragment
struct Spec
    re List[float]
    im List[float]

struct Spectrum
    re List[float]
    im List[float]

fn inverse(s Spectrum) float
    s.re[0] + s.im[0]

fn irfft_with(s Spec) float
    inverse(Spectrum(re: s.re, im: s.im))

fn block(re List[float], im List[float]) float
    irfft_with(Spec(re: re, im: im))
```

`block` builds the `Spec` for this one call and never reads it again, so both copies in `irfft_with` copy lists
nobody else will read. ADR 1784 hands a struct over when the function copies the whole of it, and ADR 1793 takes
a list out of a struct a call has just returned; neither covers a parameter taken apart field by field. Lyric
Studio's filter did this twice for every block of audio.

## Decision

A MIR pass `compiler/mir/ownpart.ail`, run in `inline_module` after `own_fields`:

- A call's argument qualifies when nobody else holds it and nothing reads it after the call: the result of a user
  function used once, by the call (as ADR 1784), or a struct built for the call, that is made earlier in the
  call's block and used only to store its fields and by this call. A stored field is the struct's own value
  (own.val.1), so its lists are nobody else's.
- The parameter must be declared without `mut`. A `mut` parameter is the caller's variable, which the caller
  reads again.
- Such a call goes to a second body of the function, `NAME$part<k>`, in which parameter `k` counts as a struct
  nobody else holds. There the rules 2 to 5 of ADR 1793 decide each copy of a list field: every use of the
  struct is one the pass follows, no word of the field is read, the copy runs once, and nothing after it reads
  the field or the whole struct. A copy that passes becomes `rt.listmove_take`, which gives the new list the
  field's elements and empties the field. The body is made only when at least one copy passes.

Every other call keeps the plain body with its copies. `AIL_OPT_OFF=ownpart` turns the pass off;
`AIL_OWNPART_REPORT=1` prints the calls it changes and why a copy stays.

## Measured

Linux x86-64, cloud container.

- A struct of 18 fields with three lists taken, built for each call: 324 M instructions before, 199 M after
  (-38%) over lists of 4, 64 and 4,096 elements.
- Lyric Studio: 11 calls changed, the seven `studio fx` outputs identical on one core and on all; list copying
  in the filter sweep 48 M to 31 M instructions, the sweep as a whole -1.0%.
- `tests/native/run/ownpart_take.ail`: 18 results the same with the pass on, off, with all three ownership
  passes off, and under `--gc low-pause`, among them the forms that keep their copies (the field read again,
  a copy in a loop, the struct handed on, a `mut` parameter, a struct read after the call).
- 2,000 random programs that keep a value and then change the original, with `mut self` methods, against the
  same program in Python: all right.

## Rejected alternatives

- **Taking the lists in the plain body whenever the parameter is not read again.** The caller may read its own
  struct after the call; only the call site knows it won't.
- **A struct built in another block than the call.** The call could then run more than once for one struct (a
  loop), and the second run would find the lists gone.
- **Handing over fields that are not lists.** A nested struct kept in place is copied word by word, which is as
  cheap as taking it; maps and sets would need their own emptying helper and showed up in no profile.
