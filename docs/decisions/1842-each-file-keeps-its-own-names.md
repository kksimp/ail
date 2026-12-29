# 1842. Each file keeps its own names

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 12 — Modules
- **Spec rules:** [mod.unit.6](../spec/12-modules.md) (new); wording of std.use.4, json.prelude.1 and err.fail.1
- **Amends:** [ADR 1140](1140-standard-text-failure.md) (a module's own `Fail` counts in that module, not in the whole program)

## Context

A program with `use std.image.png` and its own `fn hash(x int) int` failed the check inside `std/image/png.ail`: "`fn(int) int`
has no method `crc32`". The checker knows an item of module `a.b` as `a.b.NAME` and one of the root module as `NAME`, which
is also how it knows the prelude's items and the standard modules built into the compiler. So any plain name in any file
could reach the root module's item. The same cause showed in other ways:

- a module could use a function, constant, type or trait of the root module without an import;
- `use std.path as fs` in one file made `fs` mean `std.path` in every file;
- a program's own `struct Json`, `Grid`, `Heap`, `Deque` or `Fail` took the prelude's from every module and from std;
- in native code, a trait's default method was built in the file of the `impl`, with that file's names. A helper of the
  same name there was called instead of the trait's own, with no error: a wrong result from a program that passes the check.

## Decision

1. **The rule (mod.unit.6).** A name declared in one module never changes what another module's file means.
2. **The checker.** The loader notes when a plain name of another file passes by an item of the root module, or when the
   root module declares a name of the prelude part the program reads. Only then it resolves the program a second time with
   a mark on those root items, and the checker reads that copy (`compiler/load/apart.ail`, `compiler/check/apart.ail`).
   Messages show the names without the mark. Other programs are resolved once, as before.
3. **Native code.** When the root module declares a name of the prelude's, the prelude is lowered as a module of its own.
   `prelude_shadow.ail`, which left parts of the prelude out for the whole program, is deleted.
4. **Default methods.** A default method is lowered in the trait's file, for the type's key (`lower_default.ail`).

What stays an error: declaring a name of the prelude's core (`List`, `Map`, `Ord`, `print`) at the top level (mod.unit.1).

## Rejected alternatives

- **Name every root item `main.NAME` in the checker.** The clean form of the same idea, but every message, card, golden and
  tool that shows a name would have to take it off again, for a case few programs have.
- **Look a name up as a standard module first inside std.** Repairs `hash`, not `Json`, a user's second module, or a default
  method.
- **An error when a program declares the name of a standard module.** Every new std module would break programs.

## Consequences

- A program that relied on a module seeing the root module's items without an import is now refused by `ail check`; the
  native build refused most of them already.
- `use std.hash as h`, `std.crypto`, `std.hw`, `std.mem` and `std.task` under another name now build.
- Cost: `ail check` and a build of the compiler take the same time; a program with a clash resolves its names twice.
- Tests: `tests/cases/names_apart.ail`, `tests/cases/names_default.ail`, `tests/cases/std_alias_types.ail`, the packages `names_leak`,
  `names_leak_import` and `names_messages`. Every program of `tests/cases` was also run from a root module that declares about 120 names of the
  prelude's and the standard modules, with the same output as from an empty one.
