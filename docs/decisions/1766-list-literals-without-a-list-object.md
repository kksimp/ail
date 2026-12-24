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
small.push(Thing(x: 1.0, name: "", kids: [i], tag: f))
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
  shares. The block has the header, size class and accounting the list's own block had;
- push number `k` becomes a store of the element at word `k` of the block;
- the loads become the constants (pushes made, room) and the block; the last store goes.

Element expressions stay where they were, between the stores, so their order, a trap and a `?` halfway are
untouched. (A `?` between the elements splits the block; such a literal keeps its list object.)

Why the block is safe while only the frame holds it:

- It is cleared (`rt.obj_new`), so a collection between two elements scans zeros and the elements stored
  so far. The list's own block was not cleared, and was scanned through the list object up to its length.
- In a low-pause build a store into it gets its barrier as any store does (none when no call lies between
  the allocation and the store). The old word is 0. A block made during a mark is born marked; one made
  before a mark is reached from the frame at the mark's start, and what is stored into it afterwards is
  either new (born marked) or was reachable at the start.
- No stale pointer to a list object can exist, so #2831's case does not arise.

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

The compiler's own source has 1,779 such literals.

## Measurements

Cloud x86-64, one binary built with the pass and one with `AIL_OPT_OFF=listlit`.

| | off | on | change |
|---|---:|---:|---:|
| build-a-tree program, default collector, instructions (callgrind, one thread) | 8,219.5 M | 6,426.4 M | -21.8% |
| same, wall (3 runs each) | 1,462 to 1,687 ms | 1,221 to 1,319 ms | -15 to -20% |
| frame benchmark (20,000 structs with a list a frame), default collector, instructions | 4,663.6 M | 4,516.3 M | -3.2% |
| same, `--gc low-pause`, instructions | 5,301.0 M | 4,848.7 M | -8.5% |
| frame benchmark, 400 MB live, 40,000 structs a frame, 3,000 frames, default collector: collections | 21 | 18 | |
| same: time paused in all (2 runs each) | 1,035 to 1,083 ms | 598 to 642 ms | -40% |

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
- **Keeping the list object in the frame** (`salloc`): ADR 1558's cost, dead objects kept alive by stale
  frame words. The three words are plain values here.
- **An uncleared block**, as the list's own was: a collection halfway would scan stale words of a block
  reached from the frame, and a low-pause barrier would hand them to the mark.
- **Removing only the low-pause barrier of the emptying store:** it is a real overwrite of a pointer in an
  object that can be in the snapshot, so it would need a proof per site; removing the object removes the
  store.
- **Bytes-wide elements** (`List[bool]` with elements): a store of the right width per push, and a block
  sized in bytes. Left out until a program shows it matters.
