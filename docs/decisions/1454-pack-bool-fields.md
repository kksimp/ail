# 1454. Pack the `bool` fields of large structs into flag slots

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); a layout change with no syntax, approved by the coordinator
- **Topic:** 06 Memory
- **Spec rules:** [mem.layout.4](../spec/06-memory.md)

## Context

A struct object has one 8-byte slot per field (native-abi.md §2). Records of a browser or a parser hold 30 to 60 fields,
many of them `bool`, so each `bool` costs a slot to allocate, zero and scan. Part 2 of #1977 asked for packing; the scope
note proposed an identity-layout step first. [ADR 1423](1423-empty-lists-share-an-element-block.md) set the runtime-layout family of rules.

## Decision

A struct with 17 or more fields and two or more `bool` fields keeps its other fields in their own slots, in order, and
its `bool`s as bits of flag slots after them, 32 to a slot. The padding bits are zero. `structs[n]` stays the logical
view; `compiler/mir/lower_layout.ail` holds the layout. `Lower.load` and `Lower.store` find it from the object's
struct type, so every field read and write is right without a change at its caller. A literal builds each flag slot in
registers and stores it once (so native.sroa.1 still sees one store per slot); a copy moves flag slots whole; map-key
shapes use the slot types. Packing is off for generic, unique, error and standard-library structs, structs with an
`@observe` field or an `impl Hash ... uses`, programs run with `AIL_INSTRUMENT`, and `AIL_OPT_OFF=boolpack`. Constant
images and C structs do not take a packed struct (the first is computed at start-up, the second is refused).

The floor of 17 fields is above `FLAT_MAX_FIELDS` (16) and the enum-inline limit (8), so lists keeping structs in place and
enum objects holding structs are unchanged.

## Rejected alternatives

- **An identity-layout step first.** The layout is found from the object's type, so there is no field-index change to
  land alone; the off switch gives the same comparison.
- **A byte per `bool` (`load8`/`store8`).** Every pass that reads `load` and `store` (SROA, forwarding, if-conversion,
  the vectorizer) would need to learn a width; bits in a word keep them as they are.
- **Packing small structs too.** They may be kept in place in lists or inside enums, where the slot index is the
  layout; a follow-up.
- **Scalar enums and `u8` fields.** Same mechanism, later.

## Consequences

- Peak memory and allocation of a 20-field record with 14 `bool`s halve; a read is a shift and a mask of the flag slot.
- Anything that reads a packed object by slot outside the compiler's field access must use the layout (native-abi.md).
- Measured on Linux x86-64 only so far; Mac, ARM64 and Garlic are the gate's to confirm.
