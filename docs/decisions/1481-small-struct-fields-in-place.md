# 1481. A small struct field is stored in its parent struct

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's standing goal of memory closer to C with no speed loss. No syntax and no new setting
- **Topic:** Native struct layout
- **Spec rules:** [mem.layout.6](../spec/06-memory.md)
- **Amends:** [ADR 1424](1424-struct-fields-in-enum-objects.md) (the same idea for enum variants), [ADR 1454](1454-pack-bool-fields.md) (the layout table)
- **Issues:** #2070, #2029

## Context

A struct field of struct type was a pointer to a block of its own. A syntax-tree node with a `Pos`, a token with a
`Span`, a rectangle with two points: each costs a second block (8-byte header plus the fields) and a pointer slot, and
every copy of the parent copies the inner block too. A census of the compiler compiling a small program showed three
struct blocks for every node object.

## Decision

A struct field whose type is a struct of 1 to 8 slots, every slot a number, a text (`str`, `bytes`) or a `ref` (or an
optional `ref`), is stored in the parent's slots, one after another (`Lower.inline_fields`,
`compiler/mir/lower_layout.ail`). A later field's slot moves up.

- **Reading** `p.at` gives the address inside the parent, like an element of a list of in-place structs
  (native.flat.1): the existing rules copy it when it is stored, returned or passed to a `mut` place, and the collector
  finds the parent from an interior pointer.
- **Writing** `p.at = v` and `p.at.line = 3` write the words in place; building, copying and assigning a whole `mut`
  parameter copy the words.
- **Map keys and sets** use the struct's physical slot types, so the shape is unchanged in meaning.
- **Not kept in place:** a struct that is `unique`, generic (its key holds `[`), from `std`, packed (ADR 1454), or
  holds a list, map, struct, enum or a non-`ref` optional. A second copy of those would have to be deep, and a shape
  could be recursive.
- `AIL_OPT_OFF=structinline` turns it off.

## Consequences

The compiler compiling `examples/arith.ail` runs 5% fewer instructions (allocation 664M to 420M instructions under
callgrind), and a node with a `Pos` is one block instead of two.

A read-only argument that is a field kept in place, on a path a local does not own (through a `ref` or a global), is
copied before the call (`Lower.aliased_place`, `lower_excl.ail`), so a whole-field write through the `ref` during the
call does not reach the parameter, as it did not reach the old separate block. Field writes inside the struct still
reach it, as before (#2160, pre-existing aliasing of struct arguments).

## Options considered

- **Every struct field in place:** rejected, for the reasons of ADR 1424 (deep copies, recursive shapes).
- **Copy a field out into a block on every read:** rejected. An allocation per read is a speed loss.
- **Only immutable parents:** rejected. Most of the memory is in `mut` structs (tokens, nodes, layout boxes).
