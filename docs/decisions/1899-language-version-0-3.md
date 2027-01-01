# ADR 1899: The language version becomes 0.3

- **Status:** Accepted
- **Date:** 2026-12-31
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer approved the release v0.3.0 on 2026-12-31
- **Spec rules:** `mod.pkg.10`, `mod.pkg.12`, `tool.new.1`
- **Amends:** [ADR 1171](1171-language-version-0-2.md)

## Context

Since 0.2.0 the language has forms that a 0.2 compiler refuses: an `else name` block that gives a block's value
([ADR 1368](1368-else-block-as-a-block-value.md)), `TaskGroup[T]()` ([ADR 1204](1204-task-group-results.md)), and an
optional that reads as its value after `!= none` ([ADR 1182](1182-tested-optional-reads-as-its-value.md)). The compiler
still said 0.2, so an older toolchain would answer a new tree with an error at the first such form, not with
`mod.pkg.11` and the advice to update.

One change also goes the other way: a module of a 0.2 program may name an item like a prelude trait or type, and 0.3
refuses it, as it always did in the program's own file ([ADR 1868](1868-one-answer-for-one-module.md)).

## Decision

`LANG_MINOR` is 3, and `ail new` writes `ail 0.3`. Trees that say `ail 0.1` or `ail 0.2` stay accepted and print
nothing. `ail fix --migrate` rewrites the version line only: the names have an error that gives a new name.

## Rejected alternatives

- **Keep 0.2.** Nothing to change, but the line in the manifest would no longer say what a tree needs.
- **Rename the items in `--migrate`.** The error already names the place and the new name, for trees without the line too.
- **Refuse `ail 0.2` trees.** Most of them build unchanged.

## Consequences

- A 0.2 toolchain refuses a project that `ail new` of 0.3 made, and says to update.
- The next language version starts from here: the release that adds a form raises the number.
