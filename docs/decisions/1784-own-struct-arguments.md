# 1784. A struct made for a call is handed to a function that keeps its own copy

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** none new. It changes no behaviour, only which copies are made; it relies on `own.val.1` (values are independent)
- **Follows:** [ADR 1416](1416-own-argument-bodies.md), which did this for a list that is only copied and left structs "for a later change"

## Context

A parameter without `mut` shares the caller's object. A function that wants to change it binds a copy:

```ail fragment
struct Audio
    ch List[List[float]]

fn Audio.gain(mut self, g float)
    for k in 0..self.ch.len()
        for i in 0..self.ch[k].len()
            self.ch[k][i] *= g

pub fn apply(mix Audio, gains List[float]) Audio
    mut out := mix
    for g in gains
        out.gain(g)
    out
```

The copy is needed when the caller reads `mix` again. It is wasted when the caller made the value for the
call: `apply(read(path), gains)`, `x.scaled(0.5).stereo()`, `d.with_help(h).with_fix(f)`, or
`mix, sr := read(path)?` followed by one use of `mix`. Lyric Studio's song effects copy a whole song this way,
once in `Audio.stereo` (which returns `self` for a stereo song) and once in `songfx.apply`: 46 MB each for a minute of
sound. The compiler's own diagnostics are built with such calls.

## Decision

A MIR pass `compiler/mir/owntake.ail`, run in `inline_module` after `own_args`:

- A struct parameter `p` qualifies when the function copies it in exactly one place (`copy.T(p)`), that place runs at
  most once in a call (its block is in no loop), nothing read through `p` is kept (stored, returned, or given to a
  runtime function, a primitive or a function value), and no write through the copy can run before a read through
  `p`. The function gets a second body, `NAME$take<k>`, where the copy is the parameter itself.
- Reads through `p` after the copy stay allowed as long as they come before the first change of the copy
  (`mut out := mix`, then `parts_of(mix)`, then the changes): until then the two hold the same values.
- A parameter declared `mut` may be changed by what the function calls: `old := self`, then `self.step()`. It is not taken
  when a function that is given it, or a value read through it, may write it, followed through every call to the
  instructions that store; a call the pass can't follow counts as a write. The same holds when the declaration isn't known.
  Nothing changes a parameter without `mut`.
- A copy of a list alone (`reversed`, `sorted`, a slice: `rt.list_copy`) still reaches what the parameter's
  elements point to, so its result counts as read through `p` unless the elements are plain values. A deep copy
  and a user function's result are the function's own.
- A call uses the second body when argument `k` is used by nothing else and is the result of a user function (a
  return is the caller's own, `own.val.1`) or one slot of a tuple such a function returned, where the tuple is only
  taken apart and that slot is read once. The value is made earlier in the call's block, or the call's block runs
  at most once: a value made before a loop and handed over inside it stays a copy.
- Everything else keeps the copy: variables read again, fields, parameters, optionals, a copy in a loop, a parameter
  a task or a function value gets, a `defer` that reads it.
- The passes after it read what a function does from its code (the frame and result passes, the reuse of lists,
  load forwarding), so a second body that keeps its parameter is seen as one: its argument stays on the heap.
- `AIL_OPT_OFF=owntake` turns the pass off. `AIL_OWNTAKE_REPORT=1` prints each call it changes and why a
  parameter with one copy was left.

Measured on a cloud Linux x86-64 container (4 cores, other work running, so instruction counts are the firm
numbers):

| | before | after |
|---|---|---|
| 2,000,000 `new_diag(..).with_help(h).with_fix(f)` and 40 `gained(gained(song(1000000), 2.0), 0.5)`, instructions | 6.75 G | 3.67 G |
| the builders alone, ms | 404 to 418 | 197 to 238 |
| the songs alone, ms | 865 to 948 | 670 to 777 |
| Lyric Studio `fx song` filter sweep on 60 s of stereo, instructions | 1.966 G | 1.905 G |
| the same, best of 5, s | 0.309 | 0.269 |
| a copy of that command with the model left out, heap at the last collection, MB | 137 | 91 |

The pass changes 337 calls in the compiler and 129 in Lyric Studio. The compiler built with it builds itself to
the same bytes. Each of the 1,311 programs of `tests/native/run` and `examples` prints the same with the pass
on and off (52 of them use it); Lyric Studio's tests pass as before.

## Rejected alternatives

- **Take the parameter whenever the copy is its last use:** a read through the parameter after the copy was changed
  would see the change. The pass allows later reads only up to the first change.
- **Follow a named value to its last use across loops:** a value made once and handed over on every turn of a loop
  must stay a copy. The pass takes a value from another block only when the call runs at most once.
- **An ownership flag on every by-value parameter:** a larger change to both targets' calls, as in ADR 1416.
- **Leave it to the programmer (`mut` parameters):** `fn apply(mut mix Audio)` avoids the copy, and changes what
  the call means for every caller that still needs its value. The copy is only wasted for some callers, which is
  what the compiler can see and the signature can't say.
- **Enums, optionals, maps and sets in the same pass:** left out until they are measured.
