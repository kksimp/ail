# 1727. Native: tuple results with their structs, and structs picked in a branch, live in the frame

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture; 25 — Optimization strategy
- **Spec rules:** [native.stack.7, native.stack.8](../spec/23-native.md); native.sroa.2 now covers tuples. No new syntax
- **Builds on:** [0923](0923-struct-scalar-replacement.md), native.stack.1 and 2, [1726](1726-fields-inside-fields-through-the-owner.md)

## Context

The 3D frame loop of ADR 1726 has a second cause. A function that returns a tuple of structs
(`fn axes(self) (Vec3, Vec3, Vec3)`, `fn reach(..) (Vec3, Vec3)`) allocated the tuple and each struct on
every call: four and three objects an item of a 20,000-item frame. A tuple is an object of pointers to its
structs. native.stack.2 moved a struct result into the caller's frame but left tuples out, and it has no
place for objects the result points at. When such a function was inlined instead, its two ways out
(`return (low, high)` and the computed pair) met at a block parameter, which neither scalar replacement
(structs only) nor frame objects (no jump arguments) followed.

## Decision

Three steps, each in the pass that already had the mechanism.

1. **Tuples that meet at a block parameter are scalar-replaced** as structs are (`sroa.ail`, native.sroa.2;
   a tuple is an object of the same shape), and scalar replacement looks once more after it replaced
   something, because the structs a tuple held are then stored nowhere.
2. **Frame objects may be handed to a block parameter** (`stack.ail`, native.stack.8). The parameter, and
   every parameter it is handed on to, is held to the object's own rule (read, written, lent). A frame
   object has one fixed place, so the object stays on the heap when the code that builds it can run again
   while one of those parameters still holds the object built there before: when it is built in the
   parameter's own block, or in a block from which a use of the parameter is reached without passing the
   parameter's block (a backward walk over the blocks that read the parameter).
3. **Results with parts** (`sret.ail`, native.stack.7). A function that returns a tuple is converted as one
   that returns a struct is. A slot of the returned object is a part when every store into it stores an
   object of one size that the function builds and otherwise only reads, writes or lends, and the function
   never reads the slot back. The function gets one more parameter for each part and builds the part
   there. At each call the caller makes the result and its parts. The result is in the frame or not as
   native.stack.2 decides. A part is in the frame when the result is, the caller lends the result to no
   call and only reads, writes or lends that part when it loads it, and on the heap as before otherwise (a
   frame result may point at a heap part, never the other way round). Tuple results and parts count
   against a 24-word limit of their own: counted with the struct results, they took the allowance first and
   pushed a struct made in the software renderer's triangle loop to the heap (one more collection a frame
   in `tools/job3d/world.ail`). A result handed over at a join has no parts, nor one whose result and parts are more
   than the frame limit of 24 words.

A frame object may now hold the address of another frame object (the tuple and its structs). That is why a
result with parts is not lent: the borrow rule of native.stack.1 looks at what a callee does with its
parameter, not with what it loads from it. The collector scans the frame conservatively and ignores
addresses that are not in the heap; the low-pause collector's store barrier already met stores into frame
objects under native.stack.2. `AIL_OPT_OFF=sretparts` turns step 3's parts off; steps 1 and 2 go with
`sroa` and `stack`.

## Measurements (cloud x86-64, main 26bf1fb1 plus ADR 1726)

The test loop is the shadow-caster loop of `std.gfx3d` before its workaround: for each of 20,000 items a
pair of vectors from a list, a pair from a call with two ways out, a box of four vectors from a call that
itself takes three axes from a call, and two projections.

| 100 frames of 20,000 items | before | ADR 1726 | ADR 1726 and this |
|---|---:|---:|---:|
| time an item | 48 to 65 ns | 57 to 59 ns | 18 to 23 ns |
| collections | 7 | 7 | 0 |
| allocation sites left in the loop and its callees | 12 and 5 | 12 and 4 | 0 |

The compiler compiling Garlic runs 191.31 G instructions with ADR 1726 alone and 190.94 G with this as well
(callgrind, one thread; two runs of one compiler differ by 0.1%), so the passes cost no build time that
can be measured. The compiler builds itself to the same bytes again (fixed point).

## Consequences

- Functions with tuple results gain parameters (one for the result, one for each part); a call passes them
  as ordinary arguments.
- The frame limit is unchanged, so a function with several such calls keeps some results on the heap, each
  call wholly one or the other.
- Not covered: a result that is lent whole to a call (`width(pair())`), parts of parts, parts of results
  handed over at a join, enum results with parts.

## Rejected alternatives

- **One block for the result and its parts** (parts at fixed offsets behind the result): one parameter
  instead of several, but when the result must be on the heap its parts would be addresses inside another
  heap object, which the collector's exact marking of fields does not expect.
- **Returning small tuples in registers:** needs a multi-value return in MIR and both code generators, and
  does not help tuples of structs larger than the registers.
- **Lending results with parts under a deeper borrow summary** (what a callee does with values it loads from
  a parameter): possible later; the 3D loops read the parts apart.
- **Letting several objects that meet at one parameter share one frame place:** would stretch the 24-word
  limit further, but needs its own proof that none is live when the other is built. The limit was enough
  for the measured loop.
- **A larger frame limit:** ADR 1558 found that larger frames keep dead objects alive through stale words.
