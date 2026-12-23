# 1726. Native: a field inside a field is read through the struct that holds it

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture; 25 — Optimization strategy
- **Spec rules:** [native.sroa.5](../spec/23-native.md). No new syntax
- **Builds on:** [0923](0923-struct-scalar-replacement.md) (scalar replacement), native.stack.1 and 2 (frame objects,
  results built in the caller's frame), mem.layout.6 (struct fields kept in place)

## Context

A 3D frame loop over 20,000 items spent 6 to 9 ms a frame in collector pauses. One cause: a function that
returns a struct made of vectors (a box of four `Vec3`, 96 bytes) allocated on every call, where one that
returns a single `Vec3` does not. The same held for a local struct of structs and for the copy made by
`x := list[n]` when the list can change.

A struct field of a small struct type lies in place in its owner (mem.layout.6). Lowering reads `b.fwd.z` by
making the address of the inner struct (`fwd = b + 48`, or a `copy` of `b` for the first field) and loading
from that. Scalar replacement (`sroa.ail`), frame objects (`stack.ail`) and results built in the caller's
frame (`sret.ail`) each follow an object only through `load` and `store` on the object itself; an address
made from it counted as a use they could not follow, so the object stayed on the heap.

## Decision

`compiler/mir/fieldbase.ail` (native.sroa.5), run on each function before scalar replacement. A value is an
inner address when it is a `copy` of a pointer, or an `add` of a pointer and a constant that is not
negative, and that pointer is a struct, an enum, a tuple, or itself an inner address. Every `load` and
`store` through an inner address is rewritten to name the owner with the offsets added, and an inner
address nothing else uses is removed. An inner address that is still passed to a call or stored stays, and
its owner stays on the heap as before.

The rewrite changes no address that is read or written, so it holds for any pointer and needs no proof
about the object. The collector sees the owner in a register where it saw the inner address, which keeps
the same object alive. `AIL_OPT_OFF=fieldbase` turns the pass off.

## Measurements (cloud x86-64, main 26bf1fb1)

| | off | on |
|---|---:|---:|
| a call that returns a 72-byte struct of three vectors, read by the caller (2 M calls) | 72 to 75 ns, 21 collections | 70 ns, no collections |
| shadow-caster loop over 20,000 items, 100 frames (a box of four vectors and two pairs of vectors an item) | 7 collections | 7 collections |
| compiler compiles Garlic, instructions (callgrind, one thread) | 191.50 G | 191.07 G (two runs of one compiler differ by 0.1%) |
| compiler builds itself, one thread, wall (2 runs each) | 111 and 117 s | 104 and 121 s |
| size of the compiler's executable | 32,552,176 bytes | 32,490,736 bytes |

The compiler built with the pass builds itself to the same bytes again (fixed point). The caster loop's box
moves to the frame, but its pairs of vectors still allocate as often: tuples of structs are ADR 1727's,
and the two together bring that loop to no collections.

## Consequences

- Structs of structs get what structs of numbers had: no object when local, the caller's frame when
  returned and only read. The frame budget of native.stack.1 (24 words a function) is unchanged, so a
  function with many such values keeps some on the heap.
- An inner struct passed to a call that is not inlined (`box.mid.dot(d)`) still pins its owner to the heap.
  Lending an inner address is a later step.

## Rejected alternatives

- **Teaching each of the three passes about inner addresses:** three copies of the same chain-following code,
  and every later pass would need a fourth. One rewrite before them gives them the form they already read.
- **Lowering field-in-field accesses with the summed offset from the start:** the inner address is also what
  a call or a copy of the inner struct takes, so lowering would need both forms and a rule for when each is
  used; inlining also makes new inner addresses after lowering.
- **A larger frame budget, so more of these objects fit:** ADR 1558 found that larger frames keep dead
  objects alive through stale words. Not changed here.
