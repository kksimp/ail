# 1868. The check gives one answer for one module

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 12 — Modules; 22 — Tools
- **Spec rules:** [mod.unit.7](../spec/12-modules.md) (new)
- **Extends:** [ADR 1842](1842-each-file-keeps-its-own-names.md)

## Context

`std/gfx3d/gfx3d.ail` had a struct named `Drop`, the name of a prelude trait, and a local named `bytes`, a built-in type.
`ail check` of the file alone refused both; every program that imports `std.gfx3d` checked, built and ran. The checker
knows an item of module `a.b` as `a.b.NAME`, and several rules compared that name with the one written in the file, or
looked only among the root module's items.

3,100 programs with known answers (the mistakes tests, the spec's examples, the test cases) were checked alone and as an
imported module. About twenty rules answered differently, in both directions. Refused only in a module, so that a module
could not say it at all: a `match` on a union of its own error types, a pattern with its own struct's name, `any` with its
own trait, a test fixture with its teardown. Missed only in a module: every mistake of a derive generator that the module
declares, a type parameter named like one of its types, an item or a local named like a prelude type or trait, a bare call
that names both a method and a function.

## Decision

A file gives the same errors, at the same places, whether it is the program or a module that a program imports, called or
not. What a rule says holds for every module, unless the rule itself speaks of the root module or the main file.

The gate suite `samecheck` (`tools/fuzz/module/run.py`) holds it: every mistakes test, spec example, test case and std
module is checked as the root module, imported, and imported with its `main` called, and the rules and positions are
compared. What may differ is a short list in the tool, with a reason each.

This comes in two steps. The first mends what was refused wrongly and what was missed about derive generators and type
parameters. The second is about names: an item of a module named like a prelude type or trait is refused (mod.unit.1), and
two rules that code out there breaks begin as warnings in an imported module, and are errors in a file alone as before: a
local named like a prelude type (expr.bind.5), and a bare call that names a method and a function (trait.method.7). They
become errors in a later seed. Neither changed what a program does: the local and the method were taken.

## Rejected alternatives

- **Report a module's own mistakes only when it is checked alone.** Then a program builds with a module that the check
  refuses, and the mistake waits for whoever opens the file next.
- **Drop the rules for modules.** `Drop?` in a file with a struct `Drop` reads as the prelude's trait to people and tools.
- **Errors at once.** Five applications have about 55 such places; a warning gives them a seed's time.

## Consequences

- A generator's failure in a module (ct.derive.1-4, ct.gen.1) is now an error of `ail check`; before, the build said so.
- Until the second step the tool allows those three rules to be silent in a module. Prelude types that a program may declare
  itself (`Json`, `Grid`, `Heap`) stay allowed in a module.
- Tests: the packages `one_answer` and `one_answer_errors`.
