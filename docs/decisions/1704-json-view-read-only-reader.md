# 1704. `JsonView`, a read-only JSON reader beside `Json`

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** standard library: JSON (`std.json`)
- **Spec rules:** [json.view.1-5](../spec/std-json.md)

## Context

`Json` is a public enum whose arrays and objects are real lists (json.type.1), so every value of a parsed document is
an object of its own, and the collector walks them all. On `tools/bench/std` `json_big` (20 MB, parse, walk, write) a
large part of the time is that collection, and C's yyjson, which keeps a document in one tape, takes about a quarter of
the time.

## Decision

A second type, `JsonView`, keeps a document in a few lists and hands out small views of it. It is experimental,
read-only, written in the prelude, and read only when a program names it. Its methods have the names and answers of
`Json`'s, its parser gives the same errors at the same places, and `to_json` is the way to a value that can be changed.
The name says what it is: a view of a document, not a document to build.

`Json` stays the one to reach for. `JsonView` is for reading a large document once.

Measured on Linux x86-64, 25 runs, median: see the pull request that added it. About 60% of `Json`'s time and half its
memory on `json_big`; C is still about 2.5 times faster.

## Rejected alternatives

- **Laying `Json` out flat.** Its variants hold `List[Json]` and `List[JsonMember]`, which programs build, match and
  change; a tape cannot give those without building every list again.
- **Enum payloads inline in the compiler.** Declined for now (kksimp/ail#1999).
- **Views as `List` accessors (`as_arr`).** A list per array or object costs most of the gain; `items()` and
  `members()` walk the tape.
- **A view that copies the tape.** A struct's lists are copied with the struct, so each view shares the document
  through a `ref`, which also keeps it in one task (json.view.5).
