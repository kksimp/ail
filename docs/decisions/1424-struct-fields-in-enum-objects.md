# 1424. A struct in an enum variant is stored in the enum object

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's standing goal of memory closer to C with no speed loss. No syntax and no new setting
- **Topic:** Native enum layout
- **Spec rules:** [mem.layout.2](../spec/06-memory.md)
- **Amends:** [ADR 0602](0602-enums-in-the-native-subset.md) (enum objects)
- **Issue:** #1907 item 2

## Context

A variant field of struct type was a pointer to a block of its own, so a syntax-tree node `Binary(pos Pos, ...)` cost
the node block, a `Pos` block (8 + 24 bytes) and a pointer slot. The Garlic browser's engine keeps a `Pos` in every
node.

## Decision

A variant field whose type is a struct of 1 to 8 slots, every slot a number (`int`, `float`, `f32`, `bool`, `char`, a
sized integer) or a text (`str`, `bytes`), is stored in the variant's slots, one after another (`Lower.inline_width`).
The object is `8 + 8 * (1 + the words of the fields)` bytes. Other fields stay one pointer slot each.

- **Building** copies the struct's slots into the object. Such a struct has nothing that is copied deeply, so a place
  needs no copy of its own first.
- **Reading** (a pattern binding, a labelled or nested pattern, `==`, `<`, text) gives the address inside the object.
  That is a struct value like the address of an element of a list of in-place structs (native.flat.1): the existing
  rules still copy it when it is stored, returned or passed to a `mut` place, and the collector finds the object from an
  interior pointer. Enum values are immutable, so no code writes through that address.
- **Map keys and sets** hash and compare the object by a shape: `I` before an `S` shape marks a field that spans that many
  consecutive words (`map.ail`).
- **The start-up image** (Mac) writes no constant whose enum has such a field: that constant is computed at start-up.
  The image writer is not changed.

Struct fields that hold lists, structs, enums or optionals, unique types and structs of more than 8 slots are not stored
in place: a second copy would have to be deep, and a shape could be recursive.

## Options considered

- **Every struct in place:** rejected. Deep copies on every build, recursive key shapes, and the image writer would have to
  learn interior structs. The leaf structs are where the memory is (positions, spans, ranges).
- **Struct pattern bindings copied out into a block of their own:** rejected. It would add an allocation to every
  `match`, a speed loss.
- **Teach the image writer about `I` now:** deferred. It runs on the Mac only, and a constant with such an enum is rare.
