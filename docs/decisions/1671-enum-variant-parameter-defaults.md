# 1671. A variant without fields can be a parameter's default

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** functions and calls
- **Spec rules:** amends expr.call.4

## Context

ADR 1104 gave parameters defaults under the rule of struct fields (ADR 1076), which
then had no names at all. ADR 1420 let a field default to `Enum.Variant`; parameters
were left behind, so `size Size = Size.Small` was refused while the same text worked
in a struct (kksimp/ail#2861). A widget kit then has to require its size and look in
every call.

## Decision

A parameter's default may be a variant without fields, written `Enum.Variant` and
named as it is in the function's own module: the rule of `type.struct.8`, word for
word. The compiler reads the name in the module that declares the function, so a
caller needs no import and its own enum of the same name changes nothing.

## Rejected alternatives

- A bare variant (`= Small`): it reads as a constant or a function, which a default
  can't name, and struct fields don't allow it.
- A variant with fields, or a named constant: the default would no longer be readable
  where it stands, and both need the evaluation order ADR 1076 avoided.
- `size Size? = none` with an unwrap in the body: what programs do today; the default
  is hidden from the signature and from `ail api`.

## Consequences

One rule covers both kinds of default. Parameters of std.kit can become optional
later without breaking a caller.
