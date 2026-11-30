# 1356. Certain fixes for more first-draft statement forms and for module habits

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** AI understanding; diagnostics and fixes; modules
- **Spec rules:** [gram.foreign.1](../spec/03-grammar.md), [lex.str.7](../spec/02-lexical.md),
  [mod.use.4, mod.use.6, mod.vis.3](../spec/12-modules.md), [fix.auto.1](../spec/22-tools.md) (each extended; no new rule)
- **Extends:** [ADR 1130](1130-certain-fixes-applied-by-check.md), [ADR 1175](1175-more-first-draft-certain-fixes.md)

## Context

The reviews of the paid runs found that first drafts fail on forms, not names, and that only the build repairing
the draft removes a first failure (the five-reviewer verdict of 2026-11-15; the A0 note of 2026-11-21). On
2026-11-29, 40 probe drafts in the habits of Python, Rust, Go and TypeScript were checked on main f9b9e74c. Most
forms already had a certain fix. These did not, and each has exactly one AIL meaning:

| Form written | Was | Now written by the build |
|---|---|---|
| `if c: return x`, `if c return x`, `if c then return x` (also `while`, `for`) | expr.if.1 or gram.syntax.1, no fix | the statement on its own line, indented |
| `a, b := x, y` | lex.stmt.1, no fix | `a, b := (x, y)` |
| `{x:.2f}`, `{n:5d}`, `{s:>8s}` | lex.str.7, no fix | `{x:.2}`, `{n:5}`, `{s:>8}` |
| `store::load(x)` inside an expression | gram.syntax.1, no fix | `store.load(x)` |
| `from store import Item, load` | fix wrote `use store.Item`, an error; no fix for two names | one `use` line a name, then the row below |
| `use store.Item` | mod.use.4, generic help | `use store` |
| `use store` twice | mod.use.6, help says `as OTHER` | the second line removed |
| `Item(...)` where an imported module declares a private `Item` | expr.name.1 "no type named" | `store.Item(...)`; mod.vis.1 then marks it `pub` |

No model run was used: the forms come from the reviews and from drafts written by hand in other languages' habits.
A two-module draft written the Python way (`from store import Item`, bare names, no `pub`) now reaches a clean
build in one `ail run`.

## Decision

- Each row above is a certain fix (fix.auto.1): `ail check`, `build`, `run` and `test` write it.
- **One-line bodies.** The fix applies when the line holds a header, then `:` and a statement, or `then` or
  nothing and `return`, `break` or `continue`, and no `else` or `elif` follows on the line. A value `if c then a
  else b` is untouched.
- **`a, b := x, y`.** Only when the count of names equals the count of values outside brackets.
- **Format letters.** Only when the specification is valid without its last letter: `f` needs `.N` before it,
  `d` and `s` need none. `{n:d}` loses its `:` too. `x`, `b` and `e` are AIL's own and unchanged.
- **Imports.** A `use` path whose proper prefix is a module directory imports that module. A second `use` of the
  same module under the same name is removed; a clash of two different modules keeps its help.
- **A private item named bare** is qualified when exactly one imported module declares it. The existing
  mod.vis.1 fix then marks it `pub`, as it does for a qualified use.
- **A struct literal outside the module** of a struct with private fields keeps its error; the help now shows the
  `pub` lines to write and the file they go in. Nothing is written for it (decided by the designer, 2026-11-29:
  an error with its fix shown, never applied).

## Options considered

- **Help text only for these forms:** rejected. A corrected line saves a repeat failure; a rewrite saves the
  first one, which is 61% of failed compiles (verdict, section 1).
- **Accept the forms in the language** (`if c: stmt`, type letters): rejected. It is a syntax change, which needs
  the designer, and two spellings cost AI understanding (criterion 1).
- **`from m import X` rewritten straight to `use m`:** rejected. The parser can't tell an item from a submodule
  (`from std import fs` is `use std.fs`); the loader can, so it makes that step.

- **Mark the fields `pub` as a certain fix when no field of the struct is `pub`:** rejected by the designer
  (2026-11-29). A private field may be there to keep the type from being built outside its module, and a build
  must not widen a module's surface on its own.

## Consequences

- New files `compiler/syntax/habitforms.ail`, `compiler/syntax/specletter.ail`, `compiler/load/usehabits.ail`,
  `compiler/check/modhabits.ail`; call lines in `recover.ail`, `parse.ail`, `lex.ail`, `resolve.ail`, `expr.ail`,
  `call.ail`; two fix titles in `compiler/fix/sure.ail`.
- Mistakes pairs `oneline_if_colon`, `oneline_if_return`, `oneline_if_then`, `tuple_decl_values`,
  `spec_type_letter`, `path_colons_call`; package cases `module_habits`, `module_private_habits`.
- `examples/inventory/` is a program of three modules with tests in each; the `examples` gate suite runs any
  `examples/NAME/` that has `expected.out`.
- A draft that needs every module fix takes five rounds, the limit of fix.auto.1.
- Not fixed, by choice: `if b := best` on an untyped `none` local (ADR 1355), `match r` with `Ok(v)` / `Err(e)`
  arms, `s += piece` in a loop, and `xs.push(spawn f())`. Each needs a restructure a fix can't choose.
