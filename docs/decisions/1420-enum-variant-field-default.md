# 1420. A variant without fields is a struct field default

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 4 — Types
- **Rules:** amends `type.struct.8`. No new syntax
- **Issue:** #1888 (item 1)
- **Amends:** [1076](1076-struct-field-defaults.md) (struct field defaults)

## Context

A field default had to be a plain constant (ADR 1076), so `pub mode Mode = Mode.Fast` was rejected. An
enum with a "none yet" variant is the usual state field, and the workaround was to write the variant at
every literal. The rule's reason for plain constants is that a default reads the same wherever the literal
is written and has no effect. A variant without fields meets both.

## Decision

`type.struct.8` also accepts `Enum.Variant` for a variant without fields, typed as the field's type. The
name is read in the struct's own module: the loader rewrites defaults like bodies, and the native lowering
lowers a default in the module that declares the struct, so `Mode` need not be imported where the literal
is written. A variant with fields, any other `Type.name`, and a constant or call are still errors
(`type.enum.6`, `type.struct.5`, `type.struct.8`).

## Rejected alternatives

- **Bare `Fast` as the default.** Shorter, but it reads as a name, which the rule forbids, and it needs
  the field's expected type to resolve.
- **Any pure expression or constant.** Needs module scoping for every name and an evaluation order; one
  case with an evident value is enough for the issue.
- **Variants with fields built from constants.** `Value.Num(0.0)` is a call, which the rule rejects.
