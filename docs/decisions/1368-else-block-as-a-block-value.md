# 1368. `e else name` with a block, as a block's last statement, gives `e`'s value

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 8 — Errors; AI understanding
- **Spec rules:** [err.else.7](../spec/08-errors.md) (extended)
- **Amends:** [ADR 1095](1095-else-leave-as-block-tail.md) (which `else` forms are a block's value)

## Context

ADR 1095 made `e else return ...`, `else break` and `else continue` the expression of err.else.6 when it is the
last statement of a block whose value is used. The form with an indented block was left a statement:

```ail fragment
fn render(kind str, j Json) str
    match kind
        "toml" =>
            toml.write(j) else e
                return "ERR"
        _ => "?"
```

It was err.else.4 (the value is unused), and its certain fix wrote `_ := toml.write(j) else e`. The arm then had
no value, so the fixed file failed expr.if.4. The std gaps lane hit this on 2026-11-29. The draft says one thing:
the arm's value is the call's result, and the block handles the failure.

## Decision

- **err.else.7, extended:** `e else` or `e else name` followed by an indented block, as the last statement of a
  block whose value is used, is the expression of err.else.6. Its value is `e`'s success value.
- The block is err.else.2's: it leaves, or ends in a value of the success type. A block that only reports is
  err.else.2 with its usual help.
- Anywhere else the statement form stays, with err.else.4 and its `_ :=` fix. A result with no value keeps the
  statement form of err.else.5 everywhere.
- The change is one line in `ast.tail_else`, which the checker and the native lowering both call.

## Options considered

- **Keep the error and write `v := e else name`, the block, then `v`:** rejected. It needs a new name and a new
  line for a form that has one meaning, and a one-line arm (`"x" => f() else e`) can't hold it.
- **Keep the error and drop the fix in value position:** rejected. The first draft still fails, and the reader
  learns nothing the compiler did not already know.

## Consequences

- Programs that failed err.else.4 in this position now build. No program that built changes meaning.
- `tests/cases/else_tail_handler` runs the form in a match arm (block and one-line), a function tail, an `if`
  branch and on an optional. No mistakes pair: the form is no longer a mistake.
