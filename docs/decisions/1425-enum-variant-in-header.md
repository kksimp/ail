# 1425. The variant index of an enum object lives in its header word

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's standing goal of memory closer to C with no speed loss. No syntax and no new setting
- **Topic:** Native enum layout
- **Spec rules:** [mem.layout.3](../spec/06-memory.md)
- **Amends:** [ADR 0602](0602-native-enum-layout.md) (enum objects), [ADR 1424](1424-struct-fields-in-enum-objects.md)
- **Issue:** #1907 item 3

## Context

An enum object was a header word, a word for the variant index, then the fields. A variant with one scalar payload,
the `Value.Num(f64)` of a JavaScript engine, took 24 bytes of block, which the allocator rounds to a 32-byte class,
and a variant without fields (shared, built once) took 16. The index is a small number that an object can carry
elsewhere. Storing the scalar "unboxed" in the enum value itself would need a tagged word and a test on every use of
every enum, and a float does not fit beside a tag, so that was not done.

## Decision

An enum of up to 128 variants keeps the variant index in bits 9 to 15 of the object's header word (bit 8 is the mark;
the header's kind byte is still 5 and its size field still counts the payload). The payload is the fields alone, from
word 0, and a shared variant without fields has no payload. Reading the index is `(header >> 9) & 127`, one load of the word
before the object and two ALU operations; `rt.obj_new` is given the kind with the index in it, which `alloc` already
stores unchanged. An enum of more than 128 variants keeps the layout of ADR 0602 (the index in word 0). Map-key and
start-up-image shapes say which: `H` instead of `E`; the image writer keeps bits 9 to 15 of a header.

A one-field variant is 16 bytes with a block's header (was 32), a three-field variant 32 (was 48), a variant without fields
8 (was 16, the 16-byte block of the minimum class).

## Options considered

- **A tagged immediate for a small scalar payload:** rejected: a test on every enum use for a saving only where the
  payload is under 56 bits, and a float does not fit.
- **Variant index in the pointer:** rejected: pointers are interior-addressed by the collector and the index would
  have to be masked on every use.
- **A 16-bit index by taking bits of the size field:** rejected: the size field is read everywhere; 128 variants cover
  all but generated enums.
