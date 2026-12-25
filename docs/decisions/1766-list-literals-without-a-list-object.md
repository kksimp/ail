# 1766. Native: a list literal that fills an in-place field is built without a list object

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture; 25 — Optimization strategy
- **Spec rules:** [native.sroa.6](../spec/23-native.md). No new syntax
- **Builds on:** [1718](1718-list-copies-without-a-list-object.md) (the same for a list copy), the in-place
  list fields of mem.layout.7 ([1482](1482-list-fields-in-place.md))
- **Issue:** kksimp/ail#3384

## Context

A struct keeps a `List[T]` field's length, room and elements in its own slots (mem.layout.7). A list
literal that fills such a field was still built as a list of its own first:

```ail fragment
struct Thing
    x float
    name str
    kids List[int]
    tag int

mut small := List[Thing]()
small.push(Thing(x: 1.0, name: "", kids: [1], tag: 2))
```

became a list object (`rt.list_news`), a push for each element, three loads of its words into the struct,
and a store that empties the object (so that a stale pointer to it cannot mark the block for an old
length, #2831). The object is dead from then on. ADR 1718 removed the same object for a list *copied* into
such a field; a literal was left.

It was found while profiling frames of a game-shaped program inside a `--gc low-pause` mark. The store
that empties the dead object was the only store barrier of the statement that met a live old word: every
one of the 350,000 to 520,000 barrier calls of a mark came from it. (The idea that started the profile,
dropping the barrier of the stores that fill a pushed element, was measured first and dropped: their old
word is always zero, and all three barriers together cost 1 to 2 ms of a 13 ms frame, inside the noise.)

## Decision

`mir/listhead.ail` takes such a literal apart, as it does a copy. A call of `rt.list_new` or
`rt.list_news` with a constant room of at most 29 qualifies when every use of its result is, in the block
that makes it and in this order: a push (`rt.list_push`, `rt.list_pushf`) as the list, at most as many as
the room; then loads of its length, room and elements; then the store of 0 over its elements word. Then:

- the call becomes `rt.obj_new(8 * room, kind)` with the element block's kind (`KIND_LDATA`, or
  `KIND_ATOMIC` for `rt.list_news`), or `rt.empty_data` for a room of 0, which is the block an empty list
  shares. The block has the header, size class and accounting the list's own block had. Its address is
  stored in one word of the frame (`salloc`);
- push number `k` becomes a load of that word and a store of the element at word `k` of the block;
- the loads of the length and room become constants, the load of the elements a load of the frame word,
  and the last store clears the frame word.

Up to four literals of a block may be open at a time; a function's literals share those frame words.

Element expressions stay where they were, between the stores, so their order, a trap and a `?` halfway are
untouched. (A `?` between the elements splits the block; such a literal keeps its list object.)

Why the block is safe while only the frame holds it:

- It is cleared (`rt.obj_new`), so a collection between two elements scans zeros and the elements stored
  so far. The list's own block was not cleared, and was scanned through the list object up to its length.
- In a low-pause build a store into it gets its barrier as any store does. The old word is 0. A block made during a mark is born marked; one made
  before a mark is reached from the frame at the mark's start, and what is stored into it afterwards is
  either new (born marked) or was reachable at the start.
- No stale pointer to a list object can exist, so #2831's case does not arise.

### Why the address lies in a frame word

The first version kept the block's address as a plain value from the allocation to the stores into the
field. It passed every test and ran 21.8% fewer instructions on the tree program, but the compiler building a program
then had 5 to 10% more objects alive at each collection (same number of collections, heap goals of 24, 32
and 40 MB) and ran 0.5 to 0.8% more instructions, all of it marking. The value lives across the element
expressions, which are calls, so it is spilled, and the spill slot keeps the address long after the
statement: the conservative scan then marks the block whole and everything its elements hold, also after
the list grew into another block or its struct died. The list object never had this cost: it gave up its
elements with the store that this pass removed, and the elements word was read only after the struct was
made, into a register.

So the address is held where it can be cleared: a frame word written once, read for an instant at each
store, and set to 0 where the list object's elements word was. With it the compiler has 1 to 2% fewer
objects alive at a collection than with the pass off.

## What is covered

| shape | covered |
|---|---|
| `Thing(kids: [a, b])`, also nested (`Tree(first: Leaf(kids: [1]))`) and in `push(Thing(...))` | yes |
| `t.kids = [a, b]`, `[]` | yes |
| `List[int]`, `List[float]`, lists of texts, structs and lists | yes |
| a literal returned by a function small enough to be copied into its caller | yes |
| `List[bool]` and the other elements narrower than 8 bytes with elements (`[]` is covered) | no: their pushes write bytes |
| a literal of more than 29 elements | no |
| a list a called function builds (`kids: make_kids(i)`) | no: the callee makes the list object |
| a map or a text in a field | nothing to remove: the field holds the pointer, there is no second object |

The compiler's own source has about 1,780 such literals.

## Measurements

Cloud x86-64, one binary built with the pass and one with `AIL_OPT_OFF=listlit`.

| | off | on | change |
|---|---:|---:|---:|
| build-a-tree program, default collector, instructions (callgrind, one thread) | 8,219.5 M | 6,589.0 M | -19.8% |
| same, wall (3 runs each, the machine busy) | 1,692 to 1,835 ms | 1,413 to 1,475 ms | -13 to -23% |
| frame benchmark (20,000 structs with a list a frame), default collector, instructions | 4,663.6 M | 4,533.7 M | -2.8% |
| same, `--gc low-pause`, instructions | 5,490.9 M | 4,987.7 M | -9.2% |
| the compiler building the tree program, heap goal 24 MB, instructions | 5,185.6 M | 5,167.4 M | -0.35% |
| same, heap goal 32 MB | 4,896.9 M | 4,880.8 M | -0.33% |
| same, heap goal 40 MB | 4,778.9 M | 4,768.0 M | -0.23% |
| same, heap goal 1,024 MB (no collection) | 3,762.5 M | 3,755.5 M | -0.19% |
| frame benchmark, 400 MB live, 40,000 structs a frame, 3,000 frames, default collector: collections | 21 | 18 | |
| same: time paused in all | 1,076 ms | 674 ms | -37% |

The build-a-tree program makes a node with two list fields per call (`kids: [build(..), build(..)]`,
`tags: [id, depth]`). Why the pauses fall by more than the collections was not broken down.

Tests: `tests/native/run/list_head_literal.ail` prints the same with the pass on and off (pushed structs
with collections between the elements, empty literals, growth past the literal's room, copies, nested
literals, lists of lists, a map, an optional, evaluation order and a failure halfway). All 1,202 native run
programs give the output they gave before, in the default collector and in `--gc low-pause` under the
snapshot check.

## Consequences

- No runtime function is added: `rt.obj_new` and `rt.empty_data` are in every build.
- A literal's element block is cleared where it was not. For at most 29 words this is below what the
  list object cost.
- Still open from ADR 1718: a list result that the caller only takes apart (`kids: make_kids(i)`).

## Rejected alternatives

- **Lowering the literal straight into the field** (in `lower_layout.ail`): the struct's object, or a
  pushed element's room, is made after its field values are evaluated, so the literal would need a holding
  place anyway, and the element expressions would have to move past the allocation to avoid one. A pass
  over the lowered code leaves the order alone and also covers literals that arrive by inlining.
- **Keeping the whole list object in the frame** (`salloc` of three words, with the runtime's pushes):
  ADR 1558 found frames growing and dead objects kept alive by stale frame words. Here one word is kept,
  shared by a function's literals, and it is cleared.
- **The block's address as a plain value:** measured, see above.
- **Making the block after the last element is evaluated:** then the elements wait in spill slots, with
  the same stale words, one per element.
- **An uncleared block**, as the list's own was: a collection halfway would scan stale words of a block
  reached from the frame, and a low-pause barrier would hand them to the mark.
- **Removing only the low-pause barrier of the emptying store:** it is a real overwrite of a pointer in an
  object that can be in the snapshot, so it would need a proof per site; removing the object removes the
  store.
- **Bytes-wide elements** (`List[bool]` with elements): a store of the right width per push, and a block
  sized in bytes. Left out until a program shows it matters.
