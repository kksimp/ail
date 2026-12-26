# 1768. Random programs are compared with a model in Python

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 22 — Tools
- **Spec rules:** none new; checks own.val.1, own.defer.1, own.ref.1, err.prop.1-6, err.ctx.2, err.str.1, type.fn.3-10, type.map.3, type.opt.5
- **Builds on:** [ADR 0269](0269-fuzz-generator-design.md), [ADR 1194](1194-tool-reports-cross-checked-by-a-fuzz-gate.md)

## Context

On 2026-12-23 and 24 random programs found compiler faults that gave a wrong value and no error, some of them in every
seed since 2026.11.14b: a failure lost because the message of its `?` called something, a `defer` that changed the
result, elements of `xs.map(|x| v)` that were all one object, a write that went to an object already replaced. Each
sat where two or three features meet (`defer`, `?`, `ref`, function values). The hand-written cases test the
features one by one. `tools/fuzz/suite.ail` compares the built program with `ail run`, and both are the same
compiler now, so it can't see a wrong value.

## Options considered

### Option A — a generator that also knows what the program prints, in Python (chosen)
- Each piece of the program is made as its AIL text and as a small Python function that does the same. The model
  has the simplest form of the rules: every value read is a copy, a place is looked up when it is used.
- **Pros:** the expected output comes from outside AIL; the size of a program has no limit, so features meet; a
  failure is one number.
- **Cons:** Python is needed; what the model says must follow the spec by hand.

### Option B — compare the compiler's own modes (optimizer off, low-pause, ARM64) on the same programs
- **Pros:** no model. **Cons:** a fault in lowering is in every mode: none of the faults above would show. It is a good
  second use of the same programs (`--ail`), not a replacement.

### Option C — the model in AIL
- **Cons:** the model would be built by the compiler it checks.

## Decision

Option A, in `tools/fuzz/model/`: `values.py` (types, values and their text), `machine.py` (places, blocks, `defer`, failures,
calls), `program.py` (the generator) and `run.py` (checks, builds, runs, compares). The rules are in the header of
`run.py`:

- **fuzz.model.1** — `ail check` accepts the program;
- **fuzz.model.2** — `ail build` builds it;
- **fuzz.model.3** — it ends with status 0 and prints what the model says, line for line.

The gate suite `modelfuzz` runs 40 programs from seed 1, the same ones every time, so a red one can be made again from
the log. It stops itself after 15 minutes. By hand, any count and seed:

    python3 tools/fuzz/model/run.py 1000 5000

## Consequences

- With seed 2026.12.23c, 24 of the 40 programs failed: 11 were refused, 10 did not build and 3 printed something wrong.
- A new language feature that meets values, places or failures gets a line in the model.
- When the model and the compiler differ, the spec decides which one is wrong. A model mistake is mended in
  the model; the faults get a case of their own in `tests/cases/`, cut down by hand.
- Changing the generator changes the programs that a seed gives.

## Rejected alternatives

Options B and C above. New programs on every gate run: a red gate that has nothing to do with the change under
test, and that is green the next time.
