# Architecture Decision Records

Each design decision has its own file (see [ADR 0001](0001-record-decisions-as-adrs.md)).
New ADRs copy [0000-template.md](0000-template.md) and take the next free number.
ADRs are never deleted. Replaced decisions are marked `Superseded by NNNN`.

Status legend: **Accepted** is decided; the spec and code may still be catching up (see [status.md](../status.md)). **Proposed** is not decided or not built: *planned, not implemented* means the direction is chosen but no code exists, so do not read it as shipped behaviour. **Deferred**: direction chosen, not built, not in 0.1.0. **Superseded** and **Rejected** are kept for history.

| # | Title | Status | Date |
|---|---|---|---|
| [0001](0001-record-decisions-as-adrs.md) | Record design decisions as numbered ADRs | Accepted | 2026-10-04 |
| [0002](0002-normative-spec-with-rule-ids.md) | Normative specification with stable rule IDs and tested examples | Accepted | 2026-10-04 |
| [0003](0003-documentation-in-repo-markdown.md) | Documentation as Markdown in the repo; AIL docs tool later | Accepted | 2026-10-04 |
| [0004](0004-macos-arm64-only.md) | Support macOS on ARM64 only | Accepted | 2026-10-04 |
| [0005](0005-x86-64-baseline-v3.md) | x86-64 baseline is x86-64-v3, with runtime dispatch | Accepted | 2026-10-04 |
| [0006](0006-arm64-baseline-v8-2.md) | ARM64 baseline is ARMv8.2-A | Accepted | 2026-10-04 |
| [0007](0007-64-bit-little-endian-only.md) | 64-bit little-endian targets only | Accepted | 2026-10-04 |
| [0008](0008-isa-priority-policy.md) | ISA priority policy: ARM64 and x86-64 in strict lockstep | Accepted | 2026-10-04 |
| [0009](0009-custom-tooling-policy.md) | Build custom tooling unless an existing tool matches every requirement | Accepted | 2026-10-04 |
| [0010](0010-no-llvm-backend.md) | No LLVM or other external backend; existing compilers for comparison only | Accepted (amended by 0381) | 2026-10-04 |
| [0011](0011-ai-familiarity-not-a-constraint.md) | AI training-data familiarity is not a design constraint; open-source intent | Accepted | 2026-10-04 |
| [0012](0012-memory-rd-tracks.md) | Pursue four memory R&D tracks (allocation ladder, task-local heaps, in-place reuse, inferred arenas) | Accepted | 2026-10-04 |
| [0013](0013-compiler-chosen-layout.md) | Data layout compiler-chosen by default, fixed layout on request | Accepted | 2026-10-04 |
| [0014](0014-compressed-managed-references.md) | Managed references may be compressed; raw pointers stay 64-bit | Accepted | 2026-10-04 |
| [0015](0015-always-whole-program-incremental.md) | Always whole-program optimisation, with fine-grained incremental caching | Accepted | 2026-10-04 |
| [0016](0016-optimized-and-observable-debugging.md) | Debug builds are fully optimised and fully observable | Accepted | 2026-10-04 |
| [0017](0017-no-c-emission.md) | Never emit C as a path to native code | Accepted | 2026-10-04 |
| [0018](0018-optimizing-backend-from-start.md) | Build an optimising native backend from the start | Accepted | 2026-10-04 |
| [0019](0019-miscompilation-defence.md) | Four-layer defence against miscompilation | Accepted | 2026-10-04 |
| [0020](0020-linux-no-libc.md) | Linux runtime uses raw syscalls, no libc | Accepted | 2026-10-04 |
| [0021](0021-debug-info-formats.md) | Emit AIL's own debug format plus DWARF and PDB | Accepted | 2026-10-04 |
| [0022](0022-staged-self-hosting.md) | Staged self-hosting: backend written in AIL from the start | Accepted | 2026-10-04 |
| [0023](0023-rust-bootstrap.md) | Bootstrap front end and interpreter written in Rust | Accepted | 2026-10-04 |
| [0024](0024-semantic-api-from-stage-2.md) | AI semantic API starts in Stage 2 and grows each stage | Accepted | 2026-10-04 |
| [0025](0025-memory-model-atomics.md) | Abstract weak memory model; data-race-free safe code; SeqCst-default atomics | Accepted | 2026-10-04 |
| [0026](0026-hardware-feature-acceleration.md) | Portable runtime core; ISA-specific features only as optional accelerators | Accepted | 2026-10-04 |
| [0027](0027-ci-gating-all-targets.md) | All five Tier 1 targets gate every merge | Accepted; amended (interim) by 0085 | 2026-10-04 |
| [0028](0028-git-workflow.md) | Git workflow: `main` is the only long-lived branch | Accepted | 2026-10-04 |
| [0029](0029-token-efficiency-benchmarks.md) | Token-efficiency benchmarks: corpus, multiple tokenizers, AI task runs | Accepted | 2026-10-04 |
| [0030](0030-performance-benchmarks.md) | Performance benchmarks: standard suites, real apps, automated drag races | Accepted | 2026-10-04 |
| [0031](0031-hosts-and-cross-compilation.md) | Compiler runs on all five platforms and builds for all of them | Accepted | 2026-10-04 |
| [0032](0032-keep-rust-interpreter-as-oracle.md) | Keep the Rust interpreter permanently as an independent oracle | Accepted | 2026-10-04 |
| [0033](0033-indentation-blocks.md) | Blocks are delimited by indentation | Accepted | 2026-10-04 |
| [0034](0034-newline-terminated-statements.md) | Newlines end statements; no semicolons | Accepted | 2026-10-04 |
| [0035](0035-integer-overflow-traps.md) | Integer overflow traps; wrapping/saturating/checked ops are explicit | Accepted | 2026-10-04 |
| [0036](0036-drag-race-c-styles.md) | Drag races compare against both idiomatic and tuned C | Accepted | 2026-10-04 |
| [0037](0037-signature-syntax.md) | Signatures: `fn name(param Type) ReturnType`, no colons or arrows | Accepted | 2026-10-04 |
| [0038](0038-immutable-bindings-by-default.md) | Local bindings are immutable by default | Accepted | 2026-10-04 |
| [0039](0039-declaration-syntax.md) | Declarations: `x := v`, `mut x := v`; reassignment `x = v` | Accepted | 2026-10-04 |
| [0040](0040-four-space-indentation.md) | Indentation unit is four spaces; no tabs in indentation | Accepted | 2026-10-04 |
| [0041](0041-square-bracket-generics.md) | Generic arguments use `[ ]`; indexing also uses `[ ]` | Accepted | 2026-10-04 |
| [0042](0042-fn-keyword.md) | Functions are introduced by `fn` | Accepted | 2026-10-04 |
| [0043](0043-hash-comments.md) | Comments `#`, doc comments `##`, no block comments | Accepted | 2026-10-04 |
| [0044](0044-no-shadowing.md) | Names may not shadow other visible local names | Accepted | 2026-10-04 |
| [0045](0045-error-model.md) | Error model: values + `?`; bugs trap; no exceptions | Accepted | 2026-10-04 |
| [0046](0046-inferred-error-sets.md) | Error sets inferred inside a package, explicit at APIs; `T ! E`, `!T` | Accepted | 2026-10-04 |
| [0047](0047-traps-end-the-task.md) | A trap ends the current task; the parent observes it | Accepted | 2026-10-04 |
| [0048](0048-optional-shorthand.md) | No null; optional values are `T?` | Accepted | 2026-10-04 |
| [0049](0049-else-for-fallback-and-early-exit.md) | `else` handles failure: fallback values and early exit | Accepted | 2026-10-04 |
| [0050](0050-error-return-traces.md) | Automatic error return traces; optional context message | Accepted | 2026-10-04 |
| [0051](0051-no-implicit-optional-to-error.md) | No `?` on optionals in error-returning functions | Accepted | 2026-10-04 |
| [0052](0052-struct-declarations.md) | Structs: `struct Name` with indented `field Type` lines | Accepted | 2026-10-04 |
| [0053](0053-enum-declarations.md) | Enums: `enum Name` with one indented variant per line | Accepted | 2026-10-04 |
| [0054](0054-match-arm-syntax.md) | Match arms: `pattern => result` | Accepted | 2026-10-04 |
| [0055](0055-numeric-type-names.md) | Numeric types by bit width; `int`/`float` default aliases | Accepted | 2026-10-04 |
| [0056](0056-exhaustive-matching.md) | Matches must be exhaustive; `_` hiding variants is warned | Accepted | 2026-10-04 |
| [0057](0057-variant-references.md) | Variants bare where the type is known, qualified otherwise | Accepted | 2026-10-04 |
| [0058](0058-struct-literal-syntax.md) | Struct literals `Type(field: value)`; `name: value` for named args | Accepted; amended by 0142 | 2026-10-04 |
| [0059](0059-default-numeric-spelling.md) | `int`/`i64` and `float`/`f64` both canonical | Accepted | 2026-10-04 |
| [0060](0060-mutable-value-semantics.md) | AIL uses mutable value semantics | Accepted | 2026-10-04 |
| [0061](0061-call-site-mut.md) | `mut` parameters are marked `mut` at the call site | Accepted | 2026-10-04 |
| [0062](0062-second-class-borrows.md) | Second-class borrows; no lifetime annotations | Accepted | 2026-10-04 |
| [0063](0063-use-site-ref.md) | Shared mutable identity via use-site `ref T` | Accepted | 2026-10-04 |
| [0064](0064-exclusivity.md) | Exclusivity: overlap is a compile error; runtime check when undecidable | Accepted; partly superseded by 0119 | 2026-10-04 |
| [0065](0065-copy-reporting.md) | Copies implicit in source, reported by the compiler | Accepted | 2026-10-04 |
| [0066](0066-unique-resource-types.md) | Unique (non-copyable) resource types, scope-end cleanup, `defer` | Accepted | 2026-10-04 |
| [0067](0067-ref-access.md) | `ref` cells: automatic access, mutable through any copy | Accepted | 2026-10-04 |
| [0068](0068-move-parameters.md) | Ownership-taking parameters and arguments are marked `move` | Accepted | 2026-10-04 |
| [0069](0069-unique-keyword.md) | Non-copyable types are declared `unique` | Accepted | 2026-10-04 |
| [0070](0070-token-bench-tool.md) | Token-measurement tooling in `tools/tokbench/` (Python) | Accepted | 2026-10-04 |
| [0071](0071-one-command-scripts.md) | Everything a person runs is a one-command, self-setting-up script per OS | Accepted | 2026-10-04 |
| [0072](0072-dot-named-methods.md) | Methods are dot-named functions: `fn Type.name(self, ...)` | Accepted | 2026-10-04 |
| [0073](0073-explicit-trait-impls.md) | Explicit trait implementation: `impl Trait for Type` | Accepted | 2026-10-04 |
| [0074](0074-inline-generic-bounds.md) | Inline generic constraints `[T Bound]`, joined with `+` | Accepted | 2026-10-04 |
| [0075](0075-unmarked-receiver-mutation.md) | Receiver-mutating calls are not marked at the call site | Accepted | 2026-10-04 |
| [0076](0076-delegated-decisions.md) | AI decides routine questions by priority order; serious ones escalate | Accepted | 2026-10-04 |
| [0077](0077-operator-traits.md) | Fixed operator set implementable via standard traits *(delegated)* | Accepted | 2026-10-04 |
| [0078](0078-trait-typed-parameters.md) | Trait as a parameter type = anonymous static generic *(delegated)* | Accepted | 2026-10-04 |
| [0079](0079-any-dynamic-dispatch.md) | Dynamic dispatch is explicit: `any Trait` *(delegated)* | Accepted | 2026-10-04 |
| [0080](0080-generic-compilation-strategy.md) | Compiler chooses specialisation vs sharing per generic instance *(delegated)* | Accepted | 2026-10-04 |
| [0081](0081-default-methods.md) | Traits may provide default methods *(delegated)* | Accepted | 2026-10-04 |
| [0082](0082-method-placement-coherence.md) | Associated functions; placement; coherence; no ambiguous calls *(delegated)* | Accepted; amended by 0137 | 2026-10-04 |
| [0083](0083-attribute-syntax.md) | Attributes `@name(args)`, same line as the declaration *(delegated)* | Accepted | 2026-10-04 |
| [0084](0084-no-shadowing-module-names.md) | Locals can't reuse module-level, imported or prelude names *(delegated)* | Accepted | 2026-10-04 |
| [0085](0085-interim-local-testing-gate.md) | Interim gate: local Linux (AI) and macOS (designer) runs; no hosted CI | Accepted (interim) | 2026-10-04 |
| [0086](0086-finish-core-design-before-stage-2.md) | Finish the core design before Stage 2; Hello World is the first milestone | Accepted | 2026-10-04 |
| [0087](0087-private-rust-toolchain.md) | Pinned Rust toolchain installed privately inside the repository | Accepted | 2026-10-04 |
| [0088](0088-entry-point-and-print.md) | `fn main()` entry point; prelude `print` ends the line *(delegated)* | Accepted | 2026-10-04 |
| [0089](0089-strings.md) | Strings: UTF-8, `{expr}` interpolation, no direct indexing *(delegated)* | Accepted; amended by 0135 | 2026-10-04 |
| [0090](0090-collections.md) | `List`/`Map`/`Set` with `[...]`/`{...}` literals *(delegated)* | Accepted; amended by 0143 | 2026-10-04 |
| [0091](0091-control-flow.md) | Expression blocks, `if`/`elif`/`else`, `for in`, `while`, ranges *(delegated)* | Accepted | 2026-10-04 |
| [0092](0092-operators.md) | `and`/`or`/`not`; compound assignment; methods always use `()` *(delegated)* | Accepted | 2026-10-04 |
| [0093](0093-optional-values.md) | `none`; implicit wrapping into optionals *(delegated)* | Accepted | 2026-10-04 |
| [0094](0094-numeric-literals.md) | Numeric literal forms *(delegated)* | Accepted | 2026-10-04 |
| [0095](0095-colorless-tasks.md) | Colorless tasks: any function may block; no async/await | Accepted | 2026-10-04 |
| [0096](0096-scope-bound-tasks.md) | Scope-bound tasks; unique handles must be waited | Accepted | 2026-10-04 |
| [0097](0097-directory-modules.md) | A module is a directory of `.ail` files | Accepted | 2026-10-04 |
| [0098](0098-pub-visibility.md) | `pub` marks exported items; private by default | Accepted | 2026-10-04 |
| [0099](0099-qualified-imports.md) | `use a.b` imports modules; qualified names only *(delegated)* | Accepted | 2026-10-04 |
| [0100](0100-task-communication.md) | Tasks communicate by value, channels, or synchronised types *(delegated)* | Accepted | 2026-10-04 |
| [0101](0101-single-file-programs.md) | Single `.ail` files run without a manifest *(delegated)* | Accepted | 2026-10-04 |
| [0102](0102-unsafe-blocks.md) | `unsafe` blocks; packages opt in to unsafe | Accepted | 2026-10-04 |
| [0103](0103-c-header-import.md) | C via header import (own parser) or manual declarations | Accepted | 2026-10-04 |
| [0104](0104-c-calls-unsafe.md) | Every C call is unsafe; safe AIL wrappers | Accepted | 2026-10-04 |
| [0105](0105-libc-only-with-c.md) | Linux links libc only when a program uses C | Accepted | 2026-10-04 |
| [0106](0106-unsafe-operations.md) | The closed set of unsafe operations; raw pointers `*T` *(delegated)* | Accepted | 2026-10-04 |
| [0107](0107-unknown-names.md) | Every name must resolve; "did you mean" suggestions *(delegated)* | Accepted | 2026-10-04 |
| [0108](0108-call-rules-and-syntax-errors.md) | Calls: one argument per parameter, exact types; `gram.syntax.1` *(delegated)* | Accepted | 2026-10-04 |
| [0109](0109-merge-via-pull-requests.md) | Code branches merge via GitHub PRs; GitHub deletes them on merge | Accepted | 2026-10-04 |
| [0110](0110-bool.md) | `bool` with `true`/`false`; conditions must be `bool` *(delegated)* | Accepted | 2026-10-04 |
| [0111](0111-if-expression-layout.md) | `elif`/`else` align with the line that starts the `if` (corrects 0091's example) *(delegated)* | Accepted | 2026-10-04 |
| [0112](0112-operator-precedence.md) | Operator precedence; comparisons don't chain *(delegated)* | Accepted | 2026-10-04 |
| [0113](0113-struct-literal-field-order.md) | Struct literals name every field once, in any order *(delegated)* | Accepted; amended by 0142 | 2026-10-04 |
| [0114](0114-reserved-keywords.md) | Reserved keywords; no contextual keywords *(delegated)* | Accepted | 2026-10-04 |
| [0115](0115-integer-division.md) | Integer division truncates toward zero *(delegated)* | Accepted | 2026-10-04 |
| [0116](0116-core-library-basics.md) | Sizes and indexes are `int`; `len`, `push`; text forms *(delegated)* | Accepted | 2026-10-04 |
| [0117](0117-typing-rules.md) | Typing rules for fields, assignment, `match`, loops and places *(delegated)* | Accepted | 2026-10-04 |
| [0118](0118-trailing-commas.md) | A trailing comma is allowed in every comma-separated list *(delegated)* | Accepted | 2026-10-04 |
| [0119](0119-copy-read-only-overlaps.md) | A read-only argument that overlaps a `mut` argument is passed as a copy (partly supersedes 0064) | Accepted | 2026-10-05 |
| [0120](0120-error-keyword.md) | Error types are declared with the `error` keyword (amends 0114) | Accepted | 2026-10-05 |
| [0121](0121-for-mut.md) | `for mut x in xs` changes list elements in place | Accepted | 2026-10-05 |
| [0122](0122-error-unions-and-reports.md) | Error unions `A \| B`; `?` needs a matching error type; failures must be handled; default error form *(delegated)* | Accepted | 2026-10-05 |
| [0123](0123-variants-with-data.md) | Variants with data are built with named fields and matched by position *(delegated)* | Accepted; amended by 0142 | 2026-10-05 |
| [0124](0124-string-split-and-to-int.md) | `s.split(sep)` and `s.to_int()` *(delegated)* | Accepted | 2026-10-05 |
| [0125](0125-if-binding.md) | `if x := e` handles success or absence as a statement; `else err` binds the error *(delegated)* | Accepted; amended by 0139 | 2026-10-05 |
| [0126](0126-automatic-equality-and-text.md) | Every type gets `==` and a text form automatically (amends 0073) | Accepted; amended by 0133 | 2026-10-05 |
| [0127](0127-standard-comparison-and-text-traits.md) | The standard traits `Eq`, `Ord` and `ToStr`; an empty `impl` derives them *(delegated)* | Accepted; amended by 0130, 0137 | 2026-10-05 |
| [0128](0128-methods-on-generic-types.md) | Methods and `impl`s on a generic type use its bare name; `Self` *(delegated)* | Accepted | 2026-10-05 |
| [0129](0129-using-generics-and-traits.md) | Type arguments are inferred; values convert to `any Trait` implicitly; rules for `impl` blocks and `any` calls *(delegated)* | Accepted | 2026-10-05 |
| [0130](0130-floats.md) | `float` is IEEE 754 binary64, with Python's text form and a total `cmp` (details delegated) | Accepted | 2026-10-05 |
| [0131](0131-maps-and-sets.md) | Maps and sets keep insertion order; the collection API, places and loops (details delegated) | Accepted | 2026-10-05 |
| [0132](0132-module-constants.md) | Module constants: `NAME := expr` with a constant expression (details delegated) | Accepted | 2026-10-05 |
| [0133](0133-automatic-hash.md) | `Hash` is automatic, like `Eq` and `ToStr` (amends 0126) | Accepted; amended by 0955 | 2026-10-05 |
| [0134](0134-characters.md) | `char`: traits, classification, digits and code points *(delegated)* | Accepted | 2026-10-05 |
| [0135](0135-string-literals-and-methods.md) | Multi-line and raw strings, `\'`, and the `str` methods (amends 0089) *(delegated)* | Accepted | 2026-10-05 |
| [0136](0136-list-methods-and-slices.md) | List methods, open-ended slices that trap, and `xs.sum()` *(delegated)* | Accepted | 2026-10-05 |
| [0137](0137-integer-methods-and-min-max.md) | Integer arithmetic methods; `min`/`max` as `Ord` methods; inherent methods beat prelude defaults (amends 0082, 0127) *(delegated)* | Accepted | 2026-10-05 |
| [0138](0138-literal-and-or-patterns.md) | Literal patterns, or-patterns, and one-line statement arms *(delegated)* | Accepted | 2026-10-05 |
| [0139](0139-unit-results-statement-else-and-divergence.md) | `! E` results; statement `else`; divergence is a rule, not a type (amends 0125) *(delegated)* | Accepted | 2026-10-05 |
| [0140](0140-diagnostics-for-other-languages.md) | Names other languages spell differently get a fixed help *(delegated)* | Accepted | 2026-10-05 |
| [0141](0141-implicit-self.md) | Inside a method, the receiver's fields and methods are in scope by bare name | Accepted (formatter clause superseded by 1081) | 2026-10-05 |
| [0142](0142-positional-constructor-arguments.md) | Struct and variant values can be built positionally when no swap could compile (amends 0058) | Accepted | 2026-10-05 |
| [0143](0143-empty-literals-typed-by-use.md) | An empty `[]` or `{}` declared with `:=` takes its type from its first use (amends 0090) | Accepted | 2026-10-05 |
| [0144](0144-else-as-an-expression.md) | `else` is also an expression: `e else d` and `e else return ...` *(delegated)* | Accepted | 2026-10-05 |
| [0145](0145-diagnostics-schema-v1.md) | Version the JSON diagnostics as schema v1, with spans, notes and fixes *(delegated)* | Accepted | 2026-10-20 |
| [0146](0146-ail-explain.md) | `ail explain RULE` prints a rule from the embedded specification *(delegated)* | Accepted | 2026-10-20 |
| [0147](0147-typed-holes-todo.md) | Typed holes: the keyword `todo` *(delegated)* | Accepted | 2026-10-20 |
| [0150](0150-ail-api-outline.md) | `ail api` prints a program's declarations without bodies, as one-line JSON *(delegated)* | Accepted | 2026-10-20 |
| [0151](0151-stable-symbol-ids-and-references.md) | Symbols have path ids; `--symbols` lists every reference by id *(delegated)* | Accepted | 2026-10-20 |
| [0152](0152-doc-comment-attachment.md) | A doc comment is the run of `##` lines directly above a declaration *(delegated)* | Accepted | 2026-10-20 |
| [0153](0153-package-root-and-loading.md) | A package is rooted at the directory run; imports load lazily and can't form cycles *(delegated)* | Accepted | 2026-10-20 |
| [0154](0154-imports-per-file-at-the-top.md) | Imports come first, apply to their file, and need unique names *(delegated)* | Accepted | 2026-10-20 |
| [0155](0155-member-visibility-and-method-placement.md) | Methods live in their type's module; private fields block outside construction *(delegated)* | Accepted | 2026-10-20 |
| [0156](0156-bootstrap-modules-by-qualified-names.md) | The bootstrap gives every item its qualified name before checking *(delegated)* | Accepted | 2026-10-20 |
| [0157](0157-standard-os-modules.md) | The machine is reached through five built-in standard modules, `use std.fs` and friends *(delegated)* | Accepted | 2026-10-20 |
| [0158](0158-standard-io-errors.md) | Standard failures are `fs.IoError` and `proc.ProcError` with a short `kind` *(delegated)* | Accepted | 2026-10-20 |
| [0159](0159-program-arguments.md) | `ail run FILE ARGS...` gives the program its arguments and its path *(delegated)* | Accepted | 2026-10-20 |
| [0160](0160-process-runs.md) | `proc.run` runs a program directly and fails only if it can't start *(delegated)* | Accepted | 2026-10-20 |
| [0161](0161-std-json-in-the-prelude.md) | `std.json` lives in the prelude as `Json`, `parse_json`, with `float` numbers *(delegated)* | Accepted | 2026-10-20 |
| [0162](0162-optional-prelude-modules.md) | Optional prelude modules are read only when named *(delegated)* | Accepted | 2026-10-20 |
| [0163](0163-inferred-effect-sets.md) | Every function has an inferred effect set, shown by `ail effects` *(delegated)* | Accepted | 2026-10-20 |
| [0164](0164-pure-functions.md) | `@pure` rejects a function with I/O, `unsafe`, `spawn` or a capability *(delegated)* | Accepted | 2026-10-20 |
| [0165](0165-capability-denial.md) | `--deny` rejects at compile time a program that reaches a denied capability *(delegated)* | Accepted | 2026-10-20 |
| [0167](0167-test-functions-and-ail-test.md) | Tests are `@test` functions run by `ail test FILE [--json]` *(delegated)* | Accepted | 2026-10-20 |
| [0168](0168-assert-and-assert-eq.md) | `assert` and `assert_eq` are prelude functions allowed anywhere *(delegated)* | Accepted | 2026-10-20 |
| [0169](0169-canonical-formatting-style.md) | One canonical layout, written by `ail fmt`, with a 100-column limit *(delegated)* | Accepted | 2026-10-20 |
| [0170](0170-ail-fmt-command.md) | `ail fmt` reprints the token stream, and refuses any change but layout *(delegated)* | Accepted | 2026-10-20 |
| [0172](0172-spec-conformance-harness.md) | Every `ail` block in the spec runs as a conformance test, tagged by expectation *(delegated)* | Accepted | 2026-10-20 |
| [0173](0173-format-specifications-in-interpolation.md) | Interpolation takes format specs: `{x:>8}`, `{r:.2}`, `{n:0>4x}` (resolves OQ-041) *(delegated)* | Accepted | 2026-10-20 |
| [0174](0174-language-card.md) | A language card: the whole language in one read under 4,000 tokens, cut from the quick reference *(delegated)* | Accepted | 2026-10-20 |
| [0175](0175-interpreter-fast-paths.md) | Speed up the interpreter with local fast paths and a fast hasher *(delegated)* | Accepted | 2026-10-20 |
| [0176](0176-keep-name-based-locals.md) | Keep name-based local lookup in the interpreter *(delegated)* | Accepted | 2026-10-20 |
| [0177](0177-std-ui-text-grid-window.md) | `std.ui` is a window of text cells, shimmed with two pinned crates *(delegated)* | Accepted | 2026-10-20 |
| [0178](0178-window-host-on-main-thread.md) | The main thread hosts the window; the interpreter keeps the grid *(delegated)* | Accepted | 2026-10-20 |
| [0179](0179-key-events-ctrl-chords.md) | Keys are typed characters, named keys, or Ctrl chords; Command is Ctrl on macOS *(delegated)* | Accepted | 2026-10-20 |
| [0180](0180-editor-written-in-ail.md) | Ship a code editor written in AIL (`tools/edit/`), with a headless core *(delegated)* | Accepted | 2026-10-20 |
| [0181](0181-editor-screen-as-text-runs.md) | The editor's screen is a list of colored text runs plus plain rows *(delegated)* | Accepted | 2026-10-20 |
| [0182](0182-comprehensions.md) | List, set and map comprehensions: `[f(x) for x in xs if c]` *(delegated)* | Accepted | 2026-10-20 |
| [0183](0183-bare-variant-patterns.md) | A bare variant pattern matches any fields: `Rect =>` for `Rect(_, _)` *(delegated)* | Accepted | 2026-10-20 |
| [0184](0184-round-3-syntax-measurements.md) | Keep `:=`, `fn`, explicit `self`, return types and `use` lines after round-3 measurement *(delegated)* | Accepted | 2026-10-20 |
| [0186](0186-deterministic-task-scheduler.md) | Run tasks in the interpreter on a deterministic, one-at-a-time scheduler; deadlocks trap *(delegated)* | Accepted | 2026-10-20 |
| [0187](0187-trapped-and-task-groups.md) | `wait()` fails with `Trapped`; groups hold tasks that return nothing *(delegated)* | Accepted | 2026-10-20 |
| [0188](0188-channel-api.md) | Channels: `Channel[T](capacity)`, `send`, `recv() T?`, `close` *(delegated)* | Accepted | 2026-10-20 |
| [0189](0189-mutex-access-form.md) | Mutex access: `get`, `set`, `swap`, and `lock`/`unlock` pairs *(delegated)* | Accepted | 2026-10-20 |
| [0190](0190-moves-and-use-after-move.md) | Check moves on every path; only owned values move; `move` moves any type *(delegated)* | Accepted | 2026-10-20 |
| [0191](0191-cleanup-with-drop.md) | Clean up unique types with the prelude trait `Drop`; limit where unique values live *(delegated)* | Accepted | 2026-10-20 |
| [0192](0192-ref-equality-and-text.md) | Compare `ref` values by identity and show their contents *(delegated)* | Accepted | 2026-10-20 |
| [0193](0193-ref-cell-exclusivity.md) | Trap when a `ref` cell is used through another copy during a `mut` access *(delegated)* | Accepted | 2026-10-20 |
| [0194](0194-sized-numeric-types.md) | Sized numeric types: contextual literals, same-type arithmetic, trapping overflow *(delegated)* | Accepted | 2026-10-20 |
| [0195](0195-sized-numeric-conversions.md) | Sized numbers convert with `to_<type>()` methods *(delegated)* | Accepted | 2026-10-20 |
| [0196](0196-inline-attribute.md) | `@inline` is accepted and recorded as a hint *(delegated)* | Accepted | 2026-10-20 |
| [0197](0197-deprecated-attribute.md) | `@deprecated("reason")` warns at each use *(delegated)* | Accepted | 2026-10-20 |
| [0198](0198-test-properties.md) | Run a test with parameters as a property *(delegated)* | Accepted | 2026-10-20 |
| [0199](0199-property-seeds-and-shrinking.md) | Seed properties from the test name and shrink failures *(delegated)* | Accepted | 2026-10-20 |
| [0200](0200-doc-examples-as-tests.md) | Run doc-comment examples as tests *(delegated)* | Accepted | 2026-10-20 |
| [0201](0201-doc-example-output-comments.md) | Assert example output with `# => text` comments *(delegated)* | Accepted | 2026-10-20 |
| [0202](0202-more-machine-applicable-fixes.md) | Offer fixes for five more common mistakes: `mut`, `elif`, `?`, missing match arms, `use std.x` *(delegated)* | Accepted | 2026-10-20 |
| [0203](0203-ail-fix-command.md) | `ail fix` applies diagnostics' fixes until none are left *(delegated)* | Accepted | 2026-10-20 |
| [0204](0204-anchored-fix-edits.md) | The checker names some fix positions by rule, and the tool resolves them *(delegated)* | Accepted | 2026-10-20 |
| [0205](0205-related-notes-on-duplicates.md) | Duplicate declarations point at the first one *(delegated)* | Accepted | 2026-10-20 |
| [0206](0206-std-random.md) | Add `std.random` with a process-wide seedable generator *(delegated)* | Accepted | 2026-10-20 |
| [0207](0207-deterministic-mode.md) | `ail run --deterministic` and a determinism guarantee for single-task programs (resolves OQ-046) *(delegated)* | Accepted | 2026-10-20 |
| [0208](0208-str-len-counts-characters.md) | `s.len()` counts characters, `s.byte_len()` bytes (resolves OQ-043) *(delegated)* | Accepted | 2026-10-20 |
| [0209](0209-nested-optionals.md) | Nested optionals are distinct types and `none` is the outermost (resolves OQ-044) *(delegated)* | Accepted | 2026-10-20 |
| [0210](0210-contract-syntax.md) | Contracts are `requires` and `ensures` lines under the signature; `result` names the value *(delegated)* | Accepted | 2026-10-20 |
| [0211](0211-contract-runtime-checks.md) | Contracts are checked at every call and trap with the values, blaming caller or function *(delegated)* | Accepted | 2026-10-20 |
| [0212](0212-pure-conditions-and-no-contracts.md) | Conditions are pure, so `--no-contracts` can't change a program *(delegated)* | Accepted | 2026-10-20 |
| [0213](0213-contracts-in-the-api.md) | `ail api` shows contracts as part of the signature *(delegated)* | Accepted | 2026-10-20 |
| [0214](0214-list-editing-methods.md) | List `insert`, `remove_at`, `extend`, `clear`, `reverse`, `first` (resolves OQ-047) *(delegated)* | Accepted | 2026-10-20 |
| [0215](0215-str-slice-and-search-methods.md) | `str` `slice`, `char_at`, `find`, `replace`, `to_lower`, `to_upper` (resolves OQ-048) *(delegated)* | Accepted | 2026-10-20 |
| [0217](0217-agent-corpus-standing-benchmark.md) | Keep an agent-tool corpus as the standing token and speed benchmark; amends 0029 layer 1 *(delegated)* | Accepted | 2026-10-20 |
| [0218](0218-agent-corpus-conventions.md) | Conventions for the agent-tool corpus programs *(delegated)* | Accepted | 2026-10-20 |
| [0219](0219-interpreter-speed-round-two.md) | Speed up the interpreter again with int fast paths, pooled allocations and in-place updates *(delegated)* | Accepted | 2026-10-20 |
| [0220](0220-interpreter-site-caches.md) | Cache what a call site names, by the address of its expression *(delegated)* | Accepted | 2026-10-20 |
| [0221](0221-ail-skips-toolchain-probe.md) | `./ail` runs the built binary directly when it is up to date *(delegated)* | Accepted | 2026-10-20 |
| [0222](0222-four-compiler-representations.md) | The compiler has four representations: AST, HIR, MIR and machine IR *(delegated)* | Accepted | 2026-10-20 |
| [0223](0223-hir-is-the-versioned-api-shape.md) | The HIR's printed shape is the versioned API; MIR stays internal *(delegated)* | Accepted | 2026-10-20 |
| [0224](0224-incremental-cache-keys.md) | Incremental queries are keyed by stable ids and fingerprinted without spans *(delegated)* | Accepted | 2026-10-20 |
| [0225](0225-constants-call-compile-time-safe-functions.md) | Constants may call compile-time-safe functions, computed with the interpreter's semantics (amends 0132) *(delegated)* | Accepted | 2026-10-20 |
| [0226](0226-compile-time-limits-determinism-and-caching.md) | Compile-time evaluation has step and memory limits, is deterministic, and is cached by what it ran *(delegated)* | Accepted | 2026-10-20 |
| [0227](0227-derive-generators.md) | A trait may name a derive generator: a compile-time function from `TypeInfo` to AIL source *(delegated)* | Accepted | 2026-10-20 |
| [0228](0228-generated-code-is-visible-hir.md) | Generated code is ordinary HIR with a provenance link, shown by `ail api --expanded` *(delegated)* | Accepted | 2026-10-20 |
| [0229](0229-compile-time-reflection-only.md) | Reflection is compile-time only: generators receive a `TypeInfo` value *(delegated)* | Accepted | 2026-10-20 |
| [0230](0230-package-manifest-ail-pkg.md) | A package's manifest is `ail.pkg`, one line per dependency *(delegated)* | Accepted | 2026-10-20 |
| [0231](0231-path-and-git-dependencies.md) | Dependencies come from a path or a pinned git commit, under one global name; a registry waits for the designer *(delegated)* | Accepted | 2026-10-20 |
| [0232](0232-capabilities-per-dependency.md) | The manifest grants each dependency its capabilities, checked at compile time (resolves OQ-045) *(delegated)* | Accepted | 2026-10-20 |
| [0233](0233-lockfile-and-reproducible-builds.md) | `ail.lock` pins every git dependency by commit and content hash; cache keys include grants *(delegated)* | Accepted | 2026-10-20 |
| [0236](0236-automatic-parallel-loops.md) | Run provably independent loops in parallel, with results identical to sequential *(delegated)* | Accepted | 2026-10-20 |
| [0237](0237-par-for.md) | `par for` asserts independence; provable conflicts are errors *(delegated)* | Accepted | 2026-10-20 |
| [0238](0238-parallel-runtime-model.md) | One work-stealing pool for tasks and parallel loops, with a minimum-work threshold *(delegated)* | Accepted | 2026-10-20 |
| [0239](0239-float-sum-fixed-tree.md) | Float `sum()` adds in a fixed four-lane tree (amends 0136) *(delegated)* | Accepted | 2026-10-20 |
| [0240](0240-std-ui-mouse-scroll-clipboard-title.md) | `std.ui` adds mouse, scroll, clipboard and title *(delegated)* | Accepted | 2026-10-20 |
| [0241](0241-editor-tabs-and-running.md) | The editor gets tabs, a file picker, mouse input and F5/F6 runs in its window front end *(delegated)* | Accepted | 2026-10-20 |
| [0242](0242-std-ui-modifiers-method.md) | `Window.modifiers()` reports the modifiers of the last event *(delegated)* | Accepted | 2026-10-20 |
| [0243](0243-std-ui-font-size.md) | `Window.set_font_size` picks from fixed bitmap sizes and keeps the window's pixels *(delegated)* | Accepted | 2026-10-20 |
| [0244](0244-editor-rename-symbol.md) | Editor F2 renames through `ail api` references, else by whole word, after a confirming prompt *(delegated)* | Accepted | 2026-10-20 |
| [0246](0246-simd-vectorisation.md) | Vectorise independent loops on both baselines; never contract to FMA implicitly *(delegated)* | Accepted | 2026-10-20 |
| [0247](0247-std-tensor-and-accel-capability.md) | NPUs and GPUs through a `std.tensor` module and an `accel` capability (design) *(delegated)* | Accepted | 2026-10-20 |
| [0250](0250-key-functions-and-take.md) | Sort and pick by key with `by: \|x\| key`, and `xs.take(n)` *(delegated)* | Accepted | 2026-10-20 |
| [0251](0251-map-op-assign-starts-from-zero.md) | `m[k] += v` on a missing key starts from zero *(delegated)* | Accepted | 2026-10-20 |
| [0252](0252-question-mark-goes-to-else.md) | A `?` on an optional inside an `else` value goes to that `else` *(delegated)* | Accepted | 2026-10-20 |
| [0253](0253-std-path.md) | `std.path`: `dir`, `base`, `ext` and `join` on path text *(delegated)* | Accepted | 2026-10-20 |
| [0254](0254-json-typed-fields-and-set.md) | `Json` gets typed field getters and `set` *(delegated)* | Accepted | 2026-10-20 |
| [0255](0255-round-4-token-measurements.md) | Round-4 token measurements on the agent-tool corpus *(delegated)* | Accepted | 2026-10-20 |
| [0258](0258-api-locals-query.md) | `ail api --locals` lists the names in scope at a position, from facts the checker records *(delegated)* | Accepted | 2026-10-20 |
| [0259](0259-api-type-query.md) | `ail api --type` gives the type of the expression at a position, and the callee for a call *(delegated)* | Accepted | 2026-10-20 |
| [0260](0260-api-refs-query.md) | `ail api --refs` lists a symbol's definition and uses across user modules, and a local's uses in its scope *(delegated)* | Accepted | 2026-10-20 |
| [0261](0261-checker-recording-hooks.md) | The checker records locals and expression types only when `ail api` asks *(delegated)* | Accepted | 2026-10-20 |
| [0262](0262-report-foreign-syntax-once-with-help.md) | Report foreign syntax once, give every error a help, measure with a mistakes corpus *(delegated)* | Accepted | 2026-10-20 |
| [0263](0263-one-diagnostic-per-mistake-recovery.md) | One diagnostic per mistake: line-level recovery and whole-file re-indentation *(delegated)* | Accepted | 2026-10-20 |
| [0264](0264-anchored-call-rewrite-fixes.md) | Fixes that rewrite a call, a bracket form or a chained comparison are anchored to the source line *(delegated)* | Accepted | 2026-10-20 |
| [0265](0265-runtime-trace-mode.md) | `ail run --trace` writes one event per line to standard error *(delegated)* | Accepted | 2026-10-20 |
| [0266](0266-trace-budget-and-value-form.md) | Traces are budgeted, and show values structurally without user code *(delegated)* | Accepted | 2026-10-20 |
| [0267](0267-trap-snapshots.md) | A trap carries a snapshot of the stack and its values *(delegated)* | Accepted | 2026-10-20 |
| [0268](0268-watch-and-no-debugger-protocol.md) | `--watch NAME` shows a variable's assignments; no debugger protocol for now *(delegated)* | Accepted | 2026-10-20 |
| [0269](0269-fuzz-generator-design.md) | The fuzz harness generates typed programs, edge-value probes and token-level mutants from a seed *(delegated)* | Accepted | 2026-10-20 |
| [0270](0270-fuzz-properties.md) | The fuzz harness checks crash-freedom, determinism, fmt idempotence, api validity and a contracts differential *(delegated)* | Accepted | 2026-10-20 |
| [0271](0271-every-crash-becomes-a-case.md) | Every fuzz crash becomes a regression case; `repeat` and `pad_*` trap above 2^30 bytes *(delegated)* | Accepted | 2026-10-20 |
| [0272](0272-interpreter-thread-pool.md) | The interpreter runs `par for` on a pool of copied values *(delegated)* | Accepted | 2026-10-20 |
| [0273](0273-pure-tasks-off-the-scheduler.md) | Pure tasks run on their own threads; tasks with handles keep the scheduler *(delegated)* | Accepted | 2026-10-20 |
| [0274](0274-pool-fallback-runs-in-order.md) | When the pool can't give the sequential result, the loop reruns in order *(delegated)* | Accepted | 2026-10-20 |
| [0275](0275-run-parallel-flag-and-pool-log.md) | `ail run --parallel`, `AIL_THREADS` and `AIL_PAR_LOG` *(delegated)* | Accepted | 2026-10-20 |
| [0276](0276-language-card-budget-8000.md) | The language card budget is 8,000 tokens on every tokenizer (amends 0174) | Accepted | 2026-10-20 |
| [0277](0277-standard-modules-without-use.md) | Standard modules are in scope without `use` *(delegated)* | Accepted | 2026-10-20 |
| [0278](0278-messages-on-error-types.md) | Error types carry their messages *(delegated)* | Accepted | 2026-10-20 |
| [0279](0279-question-mark-on-optionals-fails-with-absent.md) | `?` on an optional fails with `Absent` where errors are inferred, and tests can fail *(delegated)* | Accepted | 2026-10-20 |
| [0280](0280-one-line-if-and-round-5-measurements.md) | One-line `if c then a else b`, `{}` typed by `m[k] op= n`, and the round-5 measurements *(delegated)* | Accepted | 2026-10-20 |
| [0281](0281-std-fs-walk-glob-metadata.md) | `std.fs` gets `walk`, `glob`, `metadata`, `rename` and `copy` *(delegated)* | Accepted | 2026-10-20 |
| [0282](0282-std-proc-input-timeout-which.md) | `proc.run` takes input and a time limit; `proc.which` and `env.vars` *(delegated)* | Accepted | 2026-10-20 |
| [0283](0283-std-net-http-client.md) | `std.net`: a minimal HTTP/1.1 client, without TLS for now *(delegated)* | Accepted | 2026-10-20 |
| [0284](0284-trailing-optional-std-parameters.md) | A standard function's trailing optional parameters may be left off *(delegated)* | Accepted | 2026-10-20 |
| [0285](0285-error-flow-diagnostics-and-fixes.md) | Error-flow diagnostics carry applicable helps and fixes *(delegated)* | Accepted | 2026-10-20 |
| [0286](0286-failure-paths-check-errors.md) | `ail check --errors`: every failure path of a function as JSON *(delegated)* | Accepted | 2026-10-20 |
| [0287](0287-inferred-error-sets-in-api-and-worked-explain.md) | Inferred error sets in `ail api`, worked examples in `ail explain` *(delegated)* | Accepted | 2026-10-20 |
| [0288](0288-run-limits-timeout-memory-steps.md) | `ail run` takes `--timeout`, `--max-memory` and `--max-steps` *(delegated)* | Accepted | 2026-10-20 |
| [0289](0289-test-coverage.md) | `ail test --coverage` reports lines and functions run *(delegated)* | Accepted | 2026-10-20 |
| [0290](0290-test-failure-shows-trap-snapshot.md) | `ail test` prints the trap snapshot under a failure *(delegated)* | Accepted | 2026-10-20 |
| [0291](0291-editor-command-palette-one-key-list.md) | The editor's command palette and README key table come from one list; format moves to Alt-Shift-F *(delegated)* | Accepted | 2026-10-20 |
| [0292](0292-editor-project-search.md) | Editor project search: Ctrl-Shift-F, matches in the pane, F4 for the next *(delegated)* | Accepted | 2026-10-20 |
| [0293](0293-editor-file-tree-and-check-all-tabs.md) | Editor file tree (Ctrl-B) and checking every tab on save, counts on tab labels *(delegated)* | Accepted | 2026-10-20 |
| [0294](0294-std-ui-styles-colors-caret.md) | `std.ui` text styles, named colors and caret shapes *(delegated)* | Accepted | 2026-10-20 |
| [0295](0295-editor-themes.md) | Editor themes recolor the default colors by kind, from an AIL module *(delegated)* | Accepted | 2026-10-20 |
| [0296](0296-env-home-and-editor-settings.md) | `env.home()`, and editor settings in `~/.ail-edit` *(delegated)* | Accepted | 2026-10-20 |
| [0297](0297-no-bytecode-tier-in-the-oracle.md) | Keep the interpreter a tree walker; the compiled form belongs to Stage 3 *(delegated)* | Superseded by 0359 | 2026-10-20 |
| [0300](0300-for-over-a-channel.md) | Iterate a channel with `for v in ch`; no `select` *(delegated)* | Accepted | 2026-10-20 |
| [0301](0301-with-mutex-block.md) | Scoped mutex access: `with m as mut x` *(delegated)* | Accepted | 2026-10-20 |
| [0302](0302-par-comprehension.md) | Parallel map: `[f(x) par for x in xs]` *(delegated)* | Accepted | 2026-10-20 |
| [0303](0303-contract-old.md) | `old(e)` in `ensures`: the value on entry *(delegated)* | Accepted | 2026-10-20 |
| [0304](0304-trait-contract-inheritance.md) | Implementations inherit trait method contracts: own `requires` weaken, own `ensures` add *(delegated)* | Accepted | 2026-10-20 |
| [0305](0305-struct-invariants.md) | Struct `invariant` lines, checked at construction and after `mut self` methods *(delegated)* | Accepted | 2026-10-20 |
| [0306](0306-derive-generators-run-while-loading.md) | The bootstrap runs derive generators while it loads the program; `TypeInfo.is_error` *(delegated)* | Accepted | 2026-10-20 |
| [0307](0307-generated-associated-functions.md) | Generated text may add associated functions of the deriving type *(delegated)* | Accepted | 2026-10-20 |
| [0308](0308-tojson-fromjson-derives.md) | `ToJson` and `FromJson` are prelude derives written in AIL *(delegated)* | Accepted | 2026-10-20 |
| [0309](0309-api-expanded-output.md) | `ail api --expanded` lists generated functions under their `impl`; built-in derives by name *(delegated)* | Accepted | 2026-10-20 |
| [0310](0310-ail-api-card-format.md) | `ail api --card`: a program's own card *(delegated)* | Accepted | 2026-10-20 |
| [0311](0311-ail-api-card-budget-and-trimming.md) | Card budget, token estimate and trimming order *(delegated)* | Accepted | 2026-10-20 |
| [0312](0312-editor-agent-panel.md) | The editor's agent panel: info (Ctrl-I), trace (Shift-F5) and failure paths (Ctrl-Shift-E) in one pane *(delegated)* | Accepted | 2026-10-20 |
| [0313](0313-editor-coverage-overlay.md) | Editor coverage overlay (Ctrl-Shift-C) until the next edit *(delegated)* | Accepted | 2026-10-20 |
| [0314](0314-standard-modules-in-ail.md) | Standard modules written in AIL, starting with `std.ui.widgets` *(delegated)* | Accepted | 2026-10-20 |
| [0315](0315-widget-contract.md) | Widgets render pure runs and turn events into an `Action` *(delegated)* | Accepted | 2026-10-20 |
| [0316](0316-dashboard-example.md) | `examples/dashboard.ail` prints by default and opens a window with `--window` *(delegated)* | Accepted | 2026-10-20 |
| [0317](0317-move-self-receivers.md) | `move self` receivers consume the receiver; the call site is unmarked *(delegated)* | Accepted | 2026-10-20 |
| [0318](0318-unique-values-in-lists-and-maps.md) | Lists and maps may hold unique values; such a collection is unique *(delegated)* | Accepted | 2026-10-20 |
| [0319](0319-copying-methods-on-unique-collections.md) | Methods that copy elements are errors on unique collections; task handles stay out of lists *(delegated)* | Accepted | 2026-10-20 |
| [0320](0320-atomic-int-and-bool.md) | `Atomic[int]` and `Atomic[bool]`: shared cells for tasks and `par for` *(delegated)* | Accepted | 2026-10-20 |
| [0321](0321-task-cancellation.md) | Cancellation: `cancel`, `task.cancelled()`, `task.check()` *(delegated)* | Accepted | 2026-10-20 |
| [0322](0322-random-schedule-testing.md) | `--schedule=random[:SEED]`: replayable random interleavings *(delegated)* | Accepted | 2026-10-20 |
| [0323](0323-chained-call-lines.md) | A line starting with `.name` continues the statement; the formatter splits chains one call per line *(delegated)* | Accepted | 2026-10-20 |
| [0324](0324-attributes-on-their-own-line.md) | Attributes may sit on their own lines above a function, in name order *(delegated)* | Accepted | 2026-10-20 |
| [0325](0325-ail-api-on-package-directories.md) | `ail api` on package directories: outline, symbols, refs, type *(delegated)* | Accepted | 2026-10-20 |
| [0326](0326-ail-test-trace.md) | `ail test --trace` keeps a failing test's trace *(delegated)* | Accepted | 2026-10-20 |
| [0327](0327-watch-through-calls.md) | `--watch` follows a variable through `mut` calls *(delegated)* | Accepted | 2026-10-20 |
| [0328](0328-std-tensor-cpu-api.md) | `std.tensor`: an eager, value-typed `Tensor[T]` of `int` or `float` *(delegated)* | Accepted | 2026-10-20 |
| [0329](0329-std-tensor-kernels-and-dispatch.md) | Tensor kernels: AVX2, NEON or scalar at run time, one specified summation order *(delegated)* | Accepted | 2026-10-20 |
| [0330](0330-tensor-accelerator-backends-plug-in.md) | How an NPU or GPU backend plugs into `std.tensor` (design) *(delegated)* | Accepted | 2026-10-20 |
| [0331](0331-editor-program-card-view.md) | Editor program card view (Ctrl-Shift-I) from `ail api --card --json` *(delegated)* | Accepted | 2026-10-20 |
| [0332](0332-front-end-allocator.md) | `check`, `api` and `effects` use a front-end allocator (size-class free lists, huge pages) *(delegated)* | Accepted | 2026-10-20 |
| [0333](0333-no-front-end-disk-cache-yet.md) | No on-disk prelude or check-result cache yet; the saving is under 0.5 ms *(delegated)* | Accepted | 2026-10-20 |
| [0334](0334-fast-hashing-and-lexing-in-the-front-end.md) | Fast hasher in the checker, resolver and parser; keywords lexed without allocating *(delegated)* | Accepted | 2026-10-20 |
| [0335](0335-explain-and-fix-coverage.md) | Every emitted rule has an explain entry, and ten more mistakes have fixes *(delegated)* | Accepted | 2026-10-20 |
| [0336](0336-explain-listing-and-length.md) | `ail explain` lists every rule with its fix, and entries average under 120 tokens *(delegated)* | Accepted | 2026-10-20 |
| [0337](0337-agent-corpus-round-two.md) | The agent corpus grows to ten programs with Python twins; the five new ones use the round 5–7 features *(delegated)* | Accepted | 2026-10-20 |
| [0338](0338-card-json-positions.md) | `ail api --card --json` gives each declaration's file, line and col *(delegated)* | Accepted | 2026-10-20 |
| [0339](0339-editor-problems-and-sessions.md) | Editor problems pane (Ctrl-Shift-M), replace in files with preview (Ctrl-Shift-H), and tabs remembered per directory *(delegated)* | Accepted | 2026-10-20 |
| [0340](0340-set-operations.md) | `union`, `intersect` and `difference` on sets and lists *(delegated)* | Accepted | 2026-10-20 |
| [0341](0341-map-push.md) | `m.push(k, x)` appends to a list-valued map entry *(delegated)* | Accepted | 2026-10-20 |
| [0342](0342-named-arguments-for-std-optionals-rejected.md) | Named arguments for std optional parameters: measured no gain, not added *(delegated)* | Accepted | 2026-10-20 |
| [0343](0343-json-derives-maps-optionals-enum-payloads.md) | `ToJson`/`FromJson` derives for maps, any optional, enum payloads as `{"kind": ...}`, and error paths; generic `FromJson` came with ADR 0350 *(delegated)* | Accepted | 2026-10-20 |
| [0344](0344-tensor-operators-and-scalar-broadcast.md) | Tensor `+ - *`: elementwise, with a scalar on either side; matrix product stays `matmul` *(delegated)* | Accepted | 2026-10-20 |
| [0345](0345-tensor-axis-reductions-and-transpose.md) | Tensor `sum`/`max`/`mean` over an axis and `transpose`, in the one summation order *(delegated)* | Accepted | 2026-10-20 |
| [0346](0346-formatter-splits-at-binary-operators.md) | The formatter splits long lines before binary operators *(delegated)* | Accepted | 2026-10-20 |
| [0347](0347-watch-shows-collection-writes.md) | `--watch` shows writes to a collection's elements *(delegated)* | Accepted | 2026-10-20 |
| [0348](0348-supertraits.md) | Supertraits written like bounds, `trait Ord Eq` (OQ-039) *(delegated)* | Accepted | 2026-10-20 |
| [0349](0349-associated-functions-in-traits.md) | Associated functions in traits, called as `T.name()` (OQ-039) *(delegated)* | Accepted | 2026-10-20 |
| [0350](0350-default-and-generic-fromjson.md) | `Default` and generic `FromJson` through associated functions *(delegated)* | Accepted | 2026-10-20 |
| [0351](0351-cancel-trees-and-cancelled-send.md) | Cancel trees; `send` in a cancelled task drops its value *(delegated)* | Accepted | 2026-10-20 |
| [0352](0352-weaker-atomic-orderings.md) | Weaker atomic orderings as a trailing `order:` argument *(delegated)* | Accepted | 2026-10-20 |
| [0353](0353-editor-live-problems-and-reviewable-replace.md) | Editor problems list refreshes while shown; replace preview accepts or skips rows *(delegated)* | Accepted | 2026-10-20 |
| [0354](0354-editor-tests-on-save.md) | Editor tests on save (Ctrl-Shift-U) with counts in the status line *(delegated)* | Accepted | 2026-10-20 |
| [0355](0355-fetch-git-dependencies-with-system-git.md) | Fetch git dependencies with the system `git` into a read-only cache *(delegated)* | Accepted | 2026-10-20 |
| [0356](0356-ail-lock-pins-commits.md) | `ail.lock` pins each git dependency to a commit; `run` and `test` write it *(delegated)* | Accepted | 2026-10-20 |
| [0357](0357-ail-pkg-update.md) | `ail pkg update [NAME...]` re-resolves git dependencies *(delegated)* | Accepted | 2026-10-20 |
| [0358](0358-mistakes-corpus-for-rounds-5-9.md) | The mistakes corpus covers the features of rounds 5 to 9 *(delegated)* | Accepted | 2026-10-20 |
| [0359](0359-bytecode-tier-in-the-bootstrap.md) | Add a bytecode tier to the bootstrap interpreter (designer) | Superseded by 0873 | 2026-10-20 |
| [0360](0360-in-house-tls-for-std-net.md) | `https` in `std.net` through an in-house TLS implementation, not a crate (designer) | Accepted | 2026-10-20 |
| [0361](0361-bytecode-tier-design.md) | The bytecode tier: register code over the tree walker's environment, with hand-offs *(delegated)* | Superseded by 0873 | 2026-10-20 |
| [0362](0362-differential-harness-for-the-bytecode-tier.md) | `./ail selftest` runs every program on both tiers; `fuzz.prop.5` compares them *(delegated)* | Superseded by 0873 | 2026-10-20 |
| [0363](0363-bytecode-tier-methods-and-data.md) | The bytecode tier compiles method and trait calls, data construction, `match`, interpolation and `?` *(delegated)* | Superseded by 0873 | 2026-10-20 |
| [0364](0364-bytecode-tier-limits-coverage-and-traces.md) | Run limits, coverage and call and effect traces run on the bytecode tier *(delegated)* | Superseded by 0873 | 2026-10-20 |
| [0366](0366-tls-crypto-primitives.md) | TLS cryptographic primitives, constant time, tested against RFC/NIST vectors and OpenSSL *(delegated)* | Accepted | 2026-10-20 |
| [0367](0367-tls13-client-handshake.md) | The TLS 1.3 client handshake and record layer, tested on a recorded trace and live OpenSSL *(delegated)* | Accepted | 2026-10-20 |
| [0368](0368-tls-certificate-verification.md) | TLS certificate verification: X.509 chains to the platform's roots *(delegated)* | Accepted | 2026-10-20 |
| [0369](0369-https-in-std-net.md) | `https` in `std.net` over the in-house TLS 1.3 client, always verified *(delegated)* | Accepted | 2026-10-20 |
| [0371](0371-self-hosted-front-end-compared-by-dumps.md) | Compare the self-hosted lexer and parser with the bootstrap through text dumps *(delegated)* | Accepted | 2026-10-20 |
| [0372](0372-identifier-characters.md) | A name is letters, ASCII digits and `_` *(delegated)* | Accepted | 2026-10-20 |
| [0373](0373-self-hosted-diagnostics-are-rule-and-position.md) | The self-hosted front end reports a rule and a position, and runs the corpus in one process *(delegated)* | Accepted | 2026-10-20 |
| [0376](0376-syntax-tree-in-ail-and-its-json.md) | The syntax tree in AIL, `compiler/ast/`, and its JSON is the derived shape *(delegated)* | Accepted | 2026-10-20 |
| [0377](0377-checker-in-ail-ported-pass-for-pass.md) | The checker in AIL is ported pass for pass, and says what it covers *(delegated)* | Accepted | 2026-10-20 |
| [0378](0378-checker-gaps-are-skipped-not-guessed.md) | The AIL checker skips what it can't type yet, and the comparison skips it too *(delegated)* | Accepted | 2026-10-20 |
| [0379](0379-allow-attribute.md) | `@allow("rule")` before a function allows a named warning in it *(delegated)* | Accepted | 2026-10-20 |
| [0380](0380-self-hosted-checker-gate.md) | Checker changes are ported to the AIL checker in the same branch | Accepted | 2026-10-20 |
| [0740](0740-self-hosted-checker-parity-gate.md) | The self-hosted checker must match `ail check` with nothing skipped *(delegated)* | Accepted | 2026-10-20 |
| [0381](0381-driver-compilers-are-platform.md) | Accelerator drivers may compile code that AIL generates; the driver's compiler is platform (designer) | Accepted | 2026-10-20 |
| [0382](0382-no-matrix-product-operator.md) | The matrix product stays `a.matmul(b)`; no `@` operator (designer) | Accepted | 2026-10-20 |
| [0383](0383-no-package-registry.md) | No package registry: dependencies are git URLs, with tags as versions (designer) | Accepted | 2026-10-20 |
| [0384](0384-mir-shape-and-native-subset.md) | MIR: flat instructions, block parameters, built on the fly; the native subset *(delegated)* | Accepted | 2026-10-20 |
| [0385](0385-x86-64-code-generation.md) | x86-64 code generation: the C convention, scratch registers, checks that branch to trap stubs *(delegated)* | Accepted | 2026-10-20 |
| [0386](0386-linear-scan-register-allocation.md) | Register allocation by linear scan over reverse postorder, one location per value *(delegated)* | Accepted | 2026-10-20 |
| [0387](0387-static-executables-and-ail-build.md) | `ail build`: static executables with the runtime compiled from AIL, checked first *(delegated)* | Accepted | 2026-10-20 |
| [0388](0388-arm64-code-generation.md) | ARM64 code generation: AAPCS64, the same allocator, checks through the flags *(delegated)* | Accepted | 2026-10-20 |
| [0389](0389-mach-o-signed-by-the-backend.md) | Mach-O executables, dynamically loaded but importing nothing, signed ad hoc by the backend *(delegated)* | Accepted | 2026-10-20 |
| [0390](0390-native-subset-for-the-drag-race.md) | The native subset grows to the drag-race programs: arguments, `to_int() else`, constant expressions, `{x:.N}`, strings and nested lists *(delegated)* | Accepted | 2026-10-20 |
| [0391](0391-native-backend-optimisations.md) | First optimisations in the native backend: lifetime holes, MIR folding and CSE, inlining of small leaf functions, inline `push`, byte-sized `List[bool]`, ELF symbols *(delegated)* | Accepted | 2026-10-20 |
| [0392](0392-native-structs-and-methods.md) | Structs and methods in the native subset: heap header word, slots, copies at the boundary, `T.m` methods *(delegated)* | Accepted | 2026-10-20 |
| [0393](0393-native-modules.md) | Modules in the native backend: package loading, module-prefixed names, files in problems and traps *(delegated)* | Accepted | 2026-10-20 |
| [0394](0394-token-budgets-on-every-command.md) | Token budgets on every command: `--budget N`, most severe first, `--from K` *(delegated)* | Accepted | 2026-10-20 |
| [0395](0395-ail-test-update-rewrites-snapshots.md) | `ail test --update` rewrites failing literal expectations, `# =>` lines and `.out` files *(delegated)* | Accepted | 2026-10-20 |
| [0396](0396-ail-diff-semantic-diff.md) | `ail diff`: a semantic diff of declarations, diagnostics and test outcomes, also against a git revision *(delegated)* | Accepted | 2026-10-20 |
| [0397](0397-ail-edit-structured-edits-by-id.md) | `ail edit`: structured edits by declaration id, formatted and checked *(delegated)* | Accepted | 2026-10-20 |
| [0398](0398-record-and-replay.md) | Record and replay: `--record R` writes every effect's result as JSON lines, `--replay R` answers effects from it *(delegated)* | Accepted | 2026-10-20 |
| [0399](0399-compact-edits-and-diff-hunks.md) | Compact `ail edit` hunks by declaration name, `--test`, and changed lines in `ail diff` *(delegated)* | Accepted | 2026-10-20 |
| [0583](0583-native-coverage-tracker.md) | A native coverage tracker: which programs `ail build` handles, and why the rest fail *(delegated)* | Accepted | 2026-10-20 |
| [0584](0584-native-coverage-classification.md) | Native coverage: status rules, construct keys and counting *(delegated)* | Accepted | 2026-10-20 |
| [0577](0577-bounds-checks-in-counted-loops.md) | Bounds checks in counted loops: versioning with guards, hoisted loads, two-pointer loops *(delegated)* | Accepted | 2026-10-20 |
| [0578](0578-dominated-list-accesses.md) | Accesses that an earlier access or a `push` vouches for *(delegated)* | Accepted | 2026-10-20 |
| [0579](0579-list-presizing.md) | Sizing a list before the loop that fills it (`rt.list_reserve`) *(delegated)* | Accepted | 2026-10-20 |
| [0611](0611-overflow-checks-by-range-guards.md) | Overflow checks removed by range guards in versioned loops, duplicate checked operations dropped, x86-64 immediate and test forms *(delegated)* | Accepted | 2026-10-20 |
| [0618](0618-bytecode-typed-fast-paths.md) | Typed fast paths in the bytecode tier: floats, list element updates, `push`/`len`, computed `op=` and `mut` argument calls *(delegated)* | Superseded by 0873 | 2026-10-21 |
| [0670](0670-explain-examples-from-tagged-blocks.md) | `ail explain` examples: worked examples count in the audit; a `rules=` block fills a rule with no example in its section *(delegated)* | Accepted | 2026-10-21 |
| [0622](0622-loop-starts-steps-and-index-spans.md) | Versioned loops with computed starts and unchanging steps; index arithmetic bounded by a constant loop bound *(delegated)* | Accepted | 2026-10-21 |
| [0623](0623-branch-and-codegen-peepholes.md) | Branch and codegen peepholes: flipped `not` branches, bit operations into the result register, direct spill moves *(delegated)* | Accepted | 2026-10-21 |
| [0624](0624-loop-weighted-spill-choice.md) | Register allocation spills the value cheapest to keep in memory, weighted by loop depth *(delegated)* | Accepted | 2026-10-21 |
| [0646](0646-mistakes-corpus-round-two.md) | Mistakes corpus, round two: 96 programs on the batch's new features; `ail fix` resolves 60% *(delegated)* | Accepted | 2026-10-21 |
| [0647](0647-round-two-diagnostics-help-and-anchors.md) | Diagnostics for round-two mistakes: help texts, fix anchors, and rules for `<<`, tuples, `case` and open ranges *(delegated)* | Accepted | 2026-10-21 |
| [0648](0648-round-two-fix-rules-and-the-corpus-target.md) | Fix rules for round-two mistakes (renames with unchanged arguments, `=` to `:`, `@` to `matmul`, `or` to `else`), and the 60% target *(delegated)* | Accepted | 2026-10-21 |
| [0625](0625-address-folding.md) | Address folding for unchecked `base[y + k]` accesses, and callee-saved registers saved where the calls start (shrink-wrapping) *(delegated)* | Accepted | 2026-10-21 |
| [0562](0562-native-heap-size-classes-and-header.md) | Native heap: reserved region, 16 KiB pages, size-class free lists, header word *(delegated)* | Accepted | 2026-10-20 |
| [0563](0563-conservative-mark-sweep-collector.md) | The first native collector is conservative on the stack and registers, precise by kind inside objects *(delegated)* | Accepted | 2026-10-20 |
| [0564](0564-collection-trigger-and-sweep.md) | Collection trigger, sweep and measurements *(delegated)* | Accepted | 2026-10-20 |
| [0447](0447-calendar-in-ail-std-time-date.md) | The calendar is a standard module written in AIL: `std.time.date` *(delegated)* | Accepted | 2026-10-20 |
| [0448](0448-time-zones-from-the-platform-tz-database.md) | Time zones: UTC, fixed offsets and the platform tz database through `std.tz` *(delegated)* | Accepted | 2026-10-20 |
| [0449](0449-calendar-arithmetic-rules.md) | Calendar arithmetic: months clamp, days keep the wall clock, gaps and folds resolve forward *(delegated)* | Accepted | 2026-10-20 |
| [0450](0450-iso-8601-parse-and-print.md) | ISO 8601: an offset is required, `parse_in` supplies a zone, `iso()` prints round-trippable text *(delegated)* | Accepted | 2026-10-20 |
| [0451](0451-format-patterns-use-strftime-tokens.md) | `format` patterns use strftime tokens *(delegated)* | Accepted | 2026-10-20 |
| [0404](0404-native-calling-convention-and-value-layouts.md) | Native values: C-compatible calling convention, fixed layouts, runtime written in AIL on a machine model *(delegated)* | Accepted | 2026-10-20 |
| [0405](0405-native-traps.md) | Native traps print the interpreter's first line and exit 1 *(delegated)* | Accepted | 2026-10-20 |
| [0406](0406-raw-syscalls-for-native-runtime.md) | Raw syscalls for the first native runtime, including on macOS *(delegated)* | Accepted | 2026-10-20 |
| [0407](0407-bump-allocator-no-header.md) | Bump allocator over mmap, no object header, collector later *(delegated)* | Accepted | 2026-10-20 |
| [0408](0408-buffered-output.md) | Output is buffered in the runtime; errors are not *(delegated)* | Accepted | 2026-10-20 |
| [0409](0409-float-text-by-exact-digit-generation.md) | Float text by exact digit generation, written from the textbook *(delegated)* | Accepted | 2026-10-20 |
| [0412](0412-bytes-type.md) | `bytes` is an immutable value type of `u8` *(delegated)* | Accepted | 2026-10-20 |
| [0413](0413-bytes-literal.md) | The `bytes` literal is `b"..."`, ASCII with `\xHH` *(delegated)* | Accepted | 2026-10-20 |
| [0414](0414-bytes-methods.md) | `bytes` methods: strict `to_str`, lossy `text`, encodings on the type *(delegated)* | Accepted | 2026-10-20 |
| [0415](0415-binary-files-and-input.md) | Binary file and standard-input functions: `read_bytes`, `write_bytes`, `append_bytes` *(delegated)* | Accepted | 2026-10-20 |
| [0416](0416-net-bodies-as-bytes.md) | `std.net` bodies as `bytes`: new functions and last fields, `body` stays `str` *(delegated)* | Accepted | 2026-10-20 |
| [0417](0417-proc-run-bytes.md) | `proc.run_bytes`: bytes in, bytes out, `Output` unchanged *(delegated)* | Accepted | 2026-10-20 |
| [0418](0418-request-options-and-redirect-rules.md) | Request options, redirect rules and streaming deferred for `std.net` *(delegated)* | Accepted | 2026-10-20 |
| [0419](0419-http-server-as-accept-and-respond.md) | The HTTP server is `net.serve(addr)` with `accept` and `respond`; the handler form waits on function values *(delegated)* | Accepted | 2026-10-20 |
| [0420](0420-cooperative-socket-waits.md) | Network waits are cooperative: non-blocking sockets, yield, back off *(delegated)* | Accepted | 2026-10-20 |
| [0421](0421-raw-tcp-and-tls-conn.md) | Raw TCP: `Listener` and `Conn`, text first, TLS over the same `Conn` *(delegated)* | Accepted | 2026-10-20 |
| [0422](0422-net-serve-capability.md) | `net.serve` is a capability on top of `net` *(delegated)* | Accepted | 2026-10-20 |
| [0423](0423-net-platforms-and-deferred.md) | `std.net` on Windows and what is deferred *(delegated)* | Accepted | 2026-10-20 |
| [0424](0424-streaming-child-processes.md) | Streaming child processes: `proc.start`, with the child's streams as channels *(delegated)* | Accepted | 2026-10-20 |
| [0425](0425-child-is-unique-and-consumed.md) | A `Child` is a unique value, consumed by `wait` or `kill`, and ended with the program *(delegated)* | Accepted | 2026-10-20 |
| [0426](0426-scheduler-waits-for-child-streams.md) | The scheduler waits for a child's output instead of reporting a deadlock *(delegated)* | Accepted | 2026-10-20 |
| [0427](0427-task-select.md) | `task.select(chans)` waits on several channels and returns an index *(delegated)* | Accepted | 2026-10-20 |
| [0428](0428-wait-yields-and-time-limit-kills.md) | `proc.wait` lets other tasks run, and the time limit kills the child *(delegated)* | Accepted | 2026-10-20 |
| [0430](0430-unsafe-blocks-and-functions-built.md) | `unsafe` blocks and `unsafe fn`, with a manifest opt-in, are built *(delegated)* | Accepted | 2026-10-20 |
| [0431](0431-extern-c-fn-and-dynamic-loading.md) | `extern c fn` declares a C function, loaded dynamically on first call *(delegated)* | Accepted | 2026-10-20 |
| [0432](0432-c-calls-through-two-register-files.md) | C calls use two register-file trampolines, with no foreign-function library *(delegated)* | Accepted | 2026-10-20 |
| [0433](0433-raw-pointer-type.md) | `*T` is a raw pointer type with a C-layout target *(delegated)* | Accepted | 2026-10-20 |
| [0434](0434-std-mem-c-strings.md) | `std.mem` hands out C strings from C's allocator and traps on bad frees *(delegated)* | Accepted | 2026-10-20 |
| [0435](0435-pointer-operations-and-typed-alloc.md) | Pointer reads, writes and offsets are methods; blocks are bounds-checked *(delegated)* | Accepted | 2026-10-20 |
| [0436](0436-native-c-calls-by-dynamic-imports.md) | Native C calls use the platform convention and dynamic imports, planned before built *(delegated)* | Accepted | 2026-10-20 |
| [0438](0438-regex-engine-is-a-pike-vm.md) | `std.regex` is a linear-time Pike VM, without backreferences or lookaround *(delegated)* | Accepted | 2026-10-20 |
| [0439](0439-regex-syntax-is-the-re2-subset.md) | `std.regex` syntax is the RE2 subset; Unicode classes are a documented subset *(delegated)* | Accepted | 2026-10-20 |
| [0440](0440-regex-api-is-module-functions-and-values.md) | `std.regex` API: module functions over a `Regex` value; no `re"..."` literal yet *(delegated)* | Accepted | 2026-10-20 |
| [0441](0441-regex-iteration-replace-and-split-rules.md) | `find_all`, `replace` and `split` rules for empty matches *(delegated)* | Accepted | 2026-10-20 |
| [0442](0442-std-hash.md) | `std.hash`: digests over `str` now, `bytes` when it lands *(delegated)* | Accepted | 2026-10-20 |
| [0443](0443-std-compress-api.md) | `std.compress` API: `str` and `List[int]` now, one error type *(delegated)* | Accepted | 2026-10-20 |
| [0444](0444-hash64-choice.md) | `hash64` is a wyhash-style multiply-fold hash, written from scratch *(delegated)* | Accepted | 2026-10-20 |
| [0445](0445-deflate-gzip-in-house.md) | DEFLATE, gzip and CRC-32 are written in-house; measured throughput *(delegated)* | Accepted | 2026-10-20 |
| [0446](0446-zip-archives.md) | Zip archives: store and deflate, deterministic, no zip64, no escaping the target *(delegated)* | Accepted | 2026-10-20 |
| [0452](0452-match-guards.md) | Match guards: `pattern if cond => result` *(delegated)* | Accepted | 2026-10-20 |
| [0453](0453-range-patterns.md) | Range patterns: `lo..hi` and `lo..=hi` over integer and character literals *(delegated)* | Accepted | 2026-10-20 |
| [0454](0454-named-arguments.md) | Named arguments at call sites: `f(a, dy: 2, dx: 1)` *(delegated)* | Accepted | 2026-10-20 |
| [0455](0455-function-types-and-values.md) | Function types `fn(A) R`, and declared functions as values *(delegated)* | Accepted | 2026-10-20 |
| [0456](0456-calling-function-values.md) | Calling a function value, and its effects *(delegated)* | Accepted | 2026-10-20 |
| [0460](0460-drag-race-harness.md) | The drag race is one Python harness that times AIL, native AIL, C and Python from twins *(delegated)* | Accepted | 2026-10-20 |
| [0461](0461-module-fuzzers.md) | Module fuzzers are templates plus seeded input generators *(delegated)* | Accepted | 2026-10-20 |
| [0462](0462-native-differential.md) | Every pure-subset program is built and diffed against both interpreter tiers *(delegated)* | Accepted | 2026-10-20 |
| [0463](0463-rule-coverage.md) | Coverage is reported per spec rule, with per-file coverage from `ail test` *(delegated)* | Accepted | 2026-10-20 |
| [0464](0464-json-number-range.md) | A JSON number outside the float range is a parse error, and a non-finite number prints as null *(delegated)* | Accepted | 2026-10-20 |
| [0465](0465-bit-operations-as-int-methods.md) | Bit operations are `int` methods (`bit_and`, `shl`, ...), not operators (delegated) | Superseded by [1070](1070-bit-operators.md) | 2026-10-20 |
| [0468](0468-optional-none-locals-and-if-branches.md) | A `mut` local that starts as `none` takes its type from its first assignment; `if c then x else none` is `T?` *(delegated)* | Accepted | 2026-10-20 |
| [0469](0469-locals-may-shadow-functions.md) | A local may shadow a function; calling it in the local's block is `expr.call.1` *(delegated)* | Accepted | 2026-10-20 |
| [0470](0470-parenthesised-if-operand.md) | A one-line `if` is an operand in parentheses: `col + (if c then a else b)` *(delegated)* | Accepted | 2026-10-20 |
| [0471](0471-watch-on-the-bytecode-tier.md) | `--watch` runs on the bytecode tier: watched assignments and mutating calls hand off to the walker *(delegated)* | Superseded by 0873 | 2026-10-20 |
| [0477](0477-agent-corpus-round-three.md) | Agent corpus round three: ten programs on today's standard library, with Python twins (*delegated*) | Accepted | 2026-10-20 |
| [0483](0483-rule-id-audit.md) | A script audits spec rule IDs against the code; the `api.*` and `fix.*` rules are normative *(delegated)* | Accepted | 2026-10-20 |
| [0489](0489-editor-find-references.md) | Editor find references on Shift-F12 through `ail api --refs` (delegated) | Accepted | 2026-10-20 |
| [0490](0490-editor-regex-find.md) | Editor find bar: regex search on Alt-R (delegated) | Accepted | 2026-10-20 |
| [0492](0492-bench-automation.md) | One command produces the before/after benchmark table for tokens and speed (`tools/bench/run.sh`) *(delegated)* | Accepted | 2026-10-20 |
| [0498](0498-spec-examples-cite-rules.md) | Spec examples cite the rules they demonstrate; batch chapters must have zero uncovered rules *(delegated)* | Accepted | 2026-10-20 |
| [0499](0499-examples-run-on-both-tiers.md) | Every checked spec program runs under both interpreter tiers and must print the same *(delegated)* | Accepted | 2026-10-20 |
| [0500](0500-spec-example-kinds-for-tools-and-fixtures.md) | Spec examples for tools, fixtures and flags: `tool=`, `fixture=`, `flags=` *(delegated)* | Accepted | 2026-10-20 |
| [0501](0501-diagnostics-name-the-other-position.md) | Diagnostics point at the other position; the rule ID is the stable symbol *(delegated)* | Accepted | 2026-10-20 |
| [0504](0504-windows-drive-paths.md) | Windows drive paths in `std.path` and glob: a drive root is a root *(delegated)* | Accepted | 2026-10-20 |
| [0505](0505-windows-process-lookup.md) | Windows process lookup tries `PATHEXT` in `std.proc.run` *(delegated)* | Accepted | 2026-10-20 |
| [0506](0506-windows-status-checklist.md) | Windows is checked by one checklist the designer can run top to bottom *(delegated)* | Accepted | 2026-10-20 |
| [0507](0507-tensor-divide-and-activations.md) | Tensor `/` on floats, and the activations `relu`, `sigmoid`, `tanh` (AI, delegated) | Accepted | 2026-10-20 |
| [0508](0508-tensor-unary-minus.md) | Unary `-` on tensors is elementwise (AI, delegated) | Accepted | 2026-10-20 |
| [0509](0509-tensor-indexing-and-slicing.md) | Tensor `t[i]` drops the first axis, `t[lo..hi]` keeps it; `item()` (AI, delegated) | Accepted | 2026-10-20 |
| [0510](0510-licence-apache-2-with-runtime-exception.md) | Licence: Apache 2.0 with a Runtime Library Exception (designer) | Accepted | 2026-10-20 |
| [0511](0511-pdf-pages-read-on-demand.md) | The PDF reader reads pages on demand; search streams page by page (designer direction) | Accepted | 2026-10-20 |
| [0512](0512-pdf-ocr-by-nearest-shape.md) | OCR of scanned PDF pages by nearest reference shape, on demand; shapes from DejaVu and OFL fonts (designer direction) | Accepted | 2026-10-20 |
| [0513](0513-image-decoders-and-font-rasterizer-in-ail.md) | Image decoders (CCITT fax, JPEG) and a TrueType rasterizer written in AIL *(delegated)* | Accepted | 2026-10-20 |
| [0520](0520-pdf-reader-on-the-text-layer.md) | A PDF reader and viewer in AIL that searches the text layer, no OCR *(delegated)* | Accepted | 2026-10-20 |
| [0521](0521-tensor-conv2d.md) | `conv2d` on 2-D float tensors: valid, stride 1, no padding (AI, delegated) | Accepted | 2026-10-20 |
| [0522](0522-tensor-broadcasting.md) | Tensor broadcasting, NumPy-style, in `+ - * /` and `add`/`mul` (designer) | Accepted | 2026-10-20 |
| [0523](0523-tensor-argmax-clamp-round.md) | Tensor `argmax`, `argmin`, `clamp` and `round` (AI, delegated) | Accepted | 2026-10-20 |
| [0524](0524-tensor-operator-fusion.md) | Operator fusion for elementwise tensor chains, identical results (AI, delegated) | Accepted | 2026-10-20 |
| [0797](0797-tensor-f32-rounding-and-text.md) | `Tensor[f32]` rounding, scalars and text form (AI, delegated) | Accepted | 2026-10-21 |
| [0798](0798-tensor-f32-conversions.md) | `to_f32()` and `to_float()`; mixing and traces (AI, delegated) | Accepted | 2026-10-21 |
| [0813](0813-tensor-top2-margin.md) | Tensor `top2`: best, second-best and margin along an axis (AI, delegated) | Accepted | 2026-10-21 |
| [0532](0532-native-comprehensions-and-slices.md) | List comprehensions and slices in the native subset, and the MIR `trap` operation *(delegated)* | Accepted | 2026-10-20 |
| [0533](0533-native-stack-arguments.md) | Native calls pass integer arguments past the registers on the stack, as the C convention does *(delegated)* | Accepted | 2026-10-20 |
| [0534](0534-macos-os-layer-through-libsystem.md) | The macOS OS layer calls libSystem, not raw syscalls; Linux keeps raw syscalls *(delegated)* | Accepted | 2026-10-20 |
| [0535](0535-native-stack-check-on-recursive-calls.md) | Native recursion traps when the stack runs out: a check on calls that can recurse *(delegated)* | Accepted | 2026-10-20 |
| [0536](0536-native-generics-by-monomorphisation.md) | Generics and traits in native code by monomorphisation: instances named by their types, `impl` methods as methods of their type *(delegated)* | Accepted | 2026-10-20 |
| [0565](0565-native-string-runtime-calls.md) | A native `str` method is one runtime call, and its traps carry constant text *(delegated)* | Accepted | 2026-10-20 |
| [0566](0566-native-char-type.md) | `char` is a MIR type held in a register as an `int`, and `chars()` gives `List[char]` *(delegated)* | Accepted | 2026-10-20 |
| [0567](0567-native-text-of-numbers-and-unicode-tables.md) | Native text of numbers reuses the output routines, and character predicates use generated Unicode tables *(delegated)* | Accepted | 2026-10-20 |
| [0574](0574-native-optional-layout.md) | Native optionals: a pointer or 0, scalars boxed *(delegated)* | Accepted | 2026-10-20 |
| [0575](0575-native-results-error-slot.md) | Native results: the error slot and a return trace *(delegated)* | Accepted | 2026-10-20 |
| [0576](0576-native-error-values-messages.md) | Native error values: messages only, for now *(delegated)* | Accepted | 2026-10-20 |
| [0568](0568-native-map-and-set-layout.md) | Native `Map` and `Set`: one insertion-ordered table with a hash index *(delegated)* | Accepted | 2026-10-20 |
| [0569](0569-native-map-lowering.md) | Lowering `Map` and `Set` operations to runtime calls, with the interpreter's trap *(delegated)* | Accepted | 2026-10-20 |
| [0570](0570-native-constant-lists.md) | Constant lists are built once, on first use, in a global slot *(delegated)* | Superseded by 0604 | 2026-10-20 |
| [0571](0571-key-functions-inline.md) | Key functions are lowered inline, with no closure object *(delegated)* | Accepted | 2026-10-20 |
| [0572](0572-native-stable-sort.md) | Native stable sort over a list of indices *(delegated)* | Accepted | 2026-10-20 |
| [0573](0573-native-function-values.md) | Function values in native code: the address of a declared function *(delegated)* | Accepted | 2026-10-20 |
| [draft 0573a](0573a-native-function-values-deferred.md) | Function values in native code wait for the language *(delegated)* | Superseded by 0573 | 2026-10-20 |
| [0580](0580-os-calls-by-system-calls-with-a-status.md) | The OS layer is direct system calls, and a call that can fail reports a status *(delegated)* | Accepted | 2026-10-20 |
| [0581](0581-output-flush-and-entry-exit.md) | Output flushing at exit, traps, input and terminals; standard error through the same buffer *(delegated)* | Accepted | 2026-10-20 |
| [0582](0582-number-text-builder-and-format-specs.md) | Number text through a byte builder; format specifications and `to_float` in the runtime *(delegated)* | Accepted | 2026-10-20 |
| [0610](0610-self-host-bootstrap-harness.md) | A three-stage self-host bootstrap harness: fixed point plus the native tests *(delegated)* | Accepted | 2026-10-20 |
| [0612](0612-native-contracts.md) | Contracts in native code: `requires` at the call, `ensures` at each return, unchecked `.nc` copies for conditions *(delegated)* | Accepted | 2026-10-20 |
| [0613](0613-native-unsafe-and-attributes.md) | `unsafe` blocks, `@test` and `@deprecated` in native code *(delegated)* | Accepted | 2026-10-20 |
| [0614](0614-native-std-in-the-runtime.md) | `std.path`, `std.hash` and `std.random` as native runtime functions *(delegated)* | Accepted | 2026-10-20 |
| [0585](0585-self-compile-survey-tool.md) | The self-compile survey is a script that lowers each module alone *(delegated)* | Accepted | 2026-10-20 |
| [0586](0586-self-compile-blocker-ranking.md) | Self-compile blockers are ranked by problem count and owned by lane *(delegated)* | Accepted | 2026-10-20 |
| [0591](0591-native-float-round.md) | The native backend lowers `x.round()` to a runtime function (AI, delegated) | Accepted | 2026-10-20 |
| [0592](0592-std-math-float-methods.md) | Transcendental float methods (`sin`…`cbrt`), with a one-ulp bound (Designer) | Accepted | 2026-10-21 |
| [0597](0597-pe-executables-for-windows.md) | Windows x86-64 executables: PE32+ written by the backend, fixed base, no relocations *(delegated)* | Accepted | 2026-10-20 |
| [0598](0598-windows-imports-and-system-calls.md) | Windows imports: kernel32 through an import address table, Win64 convention at each call *(delegated)* | Accepted | 2026-10-20 |
| [0599](0599-native-threads-and-task-pool.md) | Native threads: `clone` and futex on Linux, one pool, replacement workers *(delegated)* | Accepted | 2026-10-20 |
| [0600](0600-native-atomics.md) | Native atomics: sequentially consistent cells, LSE on ARM64, `add` as a compare-and-swap loop *(delegated)* | Accepted | 2026-10-20 |
| [0601](0601-native-par-for.md) | Native `par for`: the body becomes a chunk function with exact accumulators *(delegated)* | Accepted | 2026-10-20 |
| [0602](0602-native-enum-layout.md) | Enums in native code: fieldless enums are `int`s, others kind-5 objects with the index in slot 0; fieldless variants are shared start-up objects; values immutable and shared *(delegated)* | Accepted | 2026-10-20 |
| [0603](0603-native-match.md) | `match` in native code: a compare chain on the variant index, bindings, guards, `|`, ranges, `int`/`bool`/`str` literals *(delegated)* | Accepted | 2026-10-20 |
| [0604](0604-native-computed-constants.md) | Computed module constants in native code: globals filled by `init.consts` before `main`, dependencies first *(delegated)* | Accepted | 2026-10-20 |
| [0702](0702-native-bytes.md) | Native `bytes`: string-object layout, literals decoded at the use, a `Byte` type that only `to_int` accepts *(delegated)* | Accepted | 2026-10-21 |
| [0619](0619-bytecode-calls-loops-and-fusion.md) | Bytecode tier: lean calls, in-place `for` variable, `while` tested after the body, fused `push`/`len` and `a[i][k]`, cheaper register writes *(delegated)* | Superseded by 0873 | 2026-10-21 |
| [0626](0626-std-csv.md) | `std.csv`: CSV as rows and records *(delegated)* | Accepted | 2026-10-21 |
| [0627](0627-std-args.md) | `std.args`: flags, options and positionals with help *(delegated)* | Accepted | 2026-10-21 |
| [0628](0628-std-log.md) | `std.log`: leveled messages on standard error *(delegated)* | Accepted | 2026-10-21 |
| [0629](0629-list-chunks-windows-counts-str-center.md) | List `chunks`, `windows`, `counts`, `flatten`; string `center`, `words`, `trim_start`, `trim_end`, `count`, `rfind` *(delegated)* | Accepted | 2026-10-21 |
| [0724](0724-quick-reference-trim.md) | Quick reference trimmed by 15% (15,176 to 12,891 tokens) with every construct kept *(delegated)* | Accepted | 2026-10-21 |
| [0711](0711-tool-driving-agent-programs.md) | Agent programs that drive AIL's own tools: the twin calls the same tool, output is byte-identical, fixtures are committed (round 5) *(delegated)* | Accepted | 2026-10-21 |
| [0732](0732-counts-and-json-reads-with-defaults.md) | `m.top(n)`, `j.text(key, default)`, `j.flag(key, default)` and `parse_json_lines(text)` *(delegated)* | Accepted | 2026-10-21 |
| [0733](0733-process-result-methods.md) | `proc.Output` has `text()` (stdout then stderr) and `ok()` *(delegated)* | Accepted | 2026-10-21 |
| [0667](0667-regex-group-all.md) | `regex.group_all`: the text of one group in every match, `""` when unset *(delegated)* | Accepted | 2026-10-21 |
| [0673](0673-definitional-rule-marker.md) | Spec rules that only describe the language carry a `[definitional]` marker and need no citation *(delegated)* | Accepted | 2026-10-21 |
| [0679](0679-native-test-runner.md) | `ail test --native`: build each `@test` function natively and compare it with the interpreter *(delegated)* | Accepted | 2026-10-21 |
| [0675](0675-round-4-syntax-candidates.md) | Round-4 syntax candidates: no `for i, x`, no inferred `main !`; `par` over chunks already works *(delegated)* | Accepted | 2026-10-21 |
| [0698](0698-card-spec-audit-for-std.md) | A std audit: every std function has a spec mention, checked by `tools/rules-audit.sh` *(delegated)* | Accepted | 2026-10-21 |
| [0631](0631-json-whole-numbers-print-without-fraction.md) | `Json.to_text` prints whole numbers without a fraction *(delegated)* | Accepted | 2026-10-21 |
| [0637](0637-http-persistent-connections-and-timeouts.md) | HTTP/1.1 client: a connection pool (keep-alive), chunked request bodies, `connect_ms` and `total_ms` timeouts *(delegated)* | Accepted | 2026-10-21 |
| [0638](0638-cookie-jar.md) | A cookie jar in the standard library, `std.net.jar`: RFC 6265 domain, path, expiry, `Secure`, `HttpOnly`; the one jar for Garlic *(delegated)* | Accepted | 2026-10-21 |
| [0639](0639-http-server-keep-alive.md) | HTTP server keeps connections alive between requests *(delegated)* | Accepted | 2026-10-21 |
| [0640](0640-samesite-and-graceful-shutdown.md) | SameSite in the cookie jar; `srv.shutdown()` stops a server without dropping requests under way *(delegated)* | Accepted | 2026-10-21 |
| [0655](0655-build-cache.md) | A content-addressed cache of finished `ail build` executables, and derive expansion with one effect inference *(delegated)* | Accepted | 2026-10-21 |
| [0656](0656-compiler-hot-paths.md) | Cold-build hot paths in the AIL compiler: a per-function profile (`AIL_BYTECODE_STATS=3`), dominators by immediate dominator, the runtime parsed once, cheaper lexer and lookahead *(delegated)* | Accepted | 2026-10-21 |
| [0658](0658-native-json.md) | `parse_json`, `Json.to_text`, `json_quote` run natively *(delegated)* | Accepted | 2026-10-21 |
| [0693](0693-test-captures-stderr.md) | `ail test` captures a test's standard error, shown under a failing test's `FAIL` line marked `!` *(delegated)* | Accepted | 2026-10-21 |
| [0716](0716-streaming-response-bodies.md) | Streaming response bodies: `net.open` returns a `net.Body` read with `read_bytes`, and a body read to its end returns its connection to the pool *(delegated)* | Accepted | 2026-10-21 |
| [0695](0695-fix-bitwise-not.md) | `ail fix` for `~name`: the bitwise-not method *(delegated)* | Accepted | 2026-10-21 |
| [0700](0700-native-exit-sleep-range-traps.md) | Native `io.exit` and `time.sleep_ms` range traps *(delegated)* | Accepted | 2026-10-21 |
| [0701](0701-native-error-context.md) | Native `?` with a context message: contexts ride at the head of the trace list *(delegated)* | Accepted | 2026-10-21 |
| [0703](0703-card-middle-trim-level.md) | `ail api --card` gets a middle trimming level (signatures and first sentences) and picks the richest level within budget; amends 0311 *(delegated)* | Accepted | 2026-10-21 |
| [0717](0717-transparent-content-encoding.md) | `std.net` sends `Accept-Encoding: gzip, deflate` and decodes the response unless the program sets the header itself *(delegated)* | Accepted | 2026-10-21 |
| [0719](0719-per-module-cards.md) | `ail api --card --module NAME` prints one module's card (api.card.6) *(delegated)* | Accepted | 2026-10-21 |
| [0720](0720-package-index-card.md) | `ail api --card --index` lists a package's modules (api.card.7) *(delegated)* | Accepted | 2026-10-21 |
| [0630](0630-is-empty-and-path-stem.md) | `is_empty` on strings and collections, and `path.stem` *(delegated)* | Accepted | 2026-10-21 |
| [0690](0690-fuzz-csv-args.md) | Fuzzers for std.csv and std.args; `csv.write` quotes a row of one empty field *(delegated)* | Accepted | 2026-10-21 |
| [0691](0691-fuzz-group-all-native-bytes.md) | Fuzzers for `regex.group_all` and native `bytes` literals *(delegated)* | Accepted | 2026-10-21 |
| [0722](0722-native-subset-help-lines.md) | `native.subset.1` problems print a `help:` line, keyed in the printer (no lower.ail edit) *(delegated)* | Accepted | 2026-10-21 |
| [0741](0741-ref-arguments-to-spawn.md) | A `ref` is not passed to a spawned task (own.ref.2) *(delegated)* | Accepted | 2026-10-21 |
| [0743](0743-operator-traits-and-constant-types.md) | `trait.op.2`, `ct.const.4` and `err.type.3` get their own diagnostics *(delegated)* | Accepted | 2026-10-21 |
| [0729](0729-api-diff-command.md) | `ail api --diff`: the public API change between two versions *(delegated)* | Accepted | 2026-10-21 |
| [0730](0730-api-diff-breaking-rules.md) | What `ail api --diff` marks as breaking *(delegated)* | Accepted | 2026-10-21 |
| [0731](0731-api-diff-output-and-budget.md) | Output of `ail api --diff` and its token budget *(delegated)* | Accepted | 2026-10-21 |
| [0734](0734-native-integer-text.md) | Native integer text: digits written from the end, one division by 10 each *(delegated)* | Accepted | 2026-10-21 |
| [0725](0725-test-cases-audit.md) | Test-case audit: one audit script, a duplicate removed, one-theme cases split *(delegated)* | Accepted | 2026-10-21 |
| [0748](0748-list-from-json-as-an-associated-call.md) | `List[T].from_json(j)`: associated calls on builtin generic types *(delegated)* | Accepted | 2026-10-21 |
| [0742](0742-compile-time-step-limit.md) | A statement-count limit on computing constants (ct.eval.3) *(delegated)* | Accepted | 2026-10-21 |
| [0746](0746-native-subset-constructs-table.md) | One table of native-subset constructs, with owners *(delegated)* | Accepted | 2026-10-21 |
| [0692](0692-fuzz-http-and-socket-templates.md) | HTTP fuzzers, `fuzz-net` templates that actually run, and the three-digit status fix *(delegated)* | Accepted | 2026-10-21 |
| [0745](0745-branch-free-if-measured-not-enabled.md) | Branch-free `if` with deferred overflow checks: built and measured, not enabled *(delegated)* | Accepted | 2026-10-21 |
| [0754](0754-stop-a-server-from-its-handler-and-poll-faster.md) | A handler stops its server with `req.stop()`; network waits poll faster *(delegated)* | Accepted | 2026-10-21 |
| [0755](0755-http-serve-dir.md) | `http.serve_dir` serves a directory *(delegated)* | Accepted | 2026-10-21 |
| [0751](0751-fs-copy-copies-a-directory-tree.md) | `fs.copy` copies a directory tree *(delegated)* | Accepted | 2026-10-21 |
| [0749](0749-regex-methods.md) | Methods on `regex.Regex` *(delegated)* | Accepted | 2026-10-21 |
| [0753](0753-checker-differential-fuzz.md) | Differential fuzzing of the self-hosted checker against `ail check`: generator, driver, 19,800 programs compared, 0 disagreements *(delegated)* | Accepted | 2026-10-21 |
| [0726](0726-native-memory-limit.md) | A memory cap for native programs, checked when the heap takes a chunk *(delegated)* | Accepted | 2026-10-21 |
| [0727](0727-native-timeout.md) | A time limit for native programs, polled at the allocator *(delegated)* | Accepted | 2026-10-21 |
| [0728](0728-native-limit-settings.md) | Where a native program gets its limits *(delegated)* | Accepted | 2026-10-21 |
| [0738](0738-map-lookup-without-key-conversion.md) | Text and integer map keys are looked up without building a `Key` *(delegated)* | Accepted | 2026-10-21 |
| [0737](0737-runtime-small-block-allocator.md) | `ail run` and `ail test` allocate small blocks from per-thread free lists *(delegated)* | Accepted | 2026-10-21 |
| [0739](0739-json-parse-builds-text-once.md) | The native JSON parser builds each text value once *(delegated)* | Accepted | 2026-10-21 |
| [0620](0620-bytecode-element-method-calls.md) | Bytecode tier: `mut self` method calls on list elements, field `op=` on `self`, nested `else` *(delegated)* | Superseded by 0873 | 2026-10-21 |
| [0621](0621-bytecode-bounds-checks-stay.md) | Bytecode tier: bounds checks stay (no safe way to drop them); what is left is the tier's design *(delegated)* | Superseded by 0873 | 2026-10-21 |
| [0759](0759-bytecode-tier-stalls-not-frames.md) | Bytecode tier: the cost left is stalls, not the frame layout; two frame redesigns measured and dropped *(delegated)* | Superseded by 0873 | 2026-10-21 |
| [0760](0760-packed-list-storage.md) | Lists of `int`, `float` and `bool` are stored packed (`Value::List(Rc<List>)`), invisible to programs; sieve 0.59 s to 0.21 s *(delegated)* | Accepted | 2026-10-21 |
| [0756](0756-bytecode-differential-fuzzing.md) | Differential fuzzing of the bytecode tier: a loop, struct and `mut self` generator, byte-identical output and traps, hand-off counts *(delegated)* | Superseded by 0873 | 2026-10-21 |
| [0757](0757-fuzz-math-special-values.md) | A fuzzer for `std.math` special values; the fuzz budget stays in the harness *(delegated)* | Accepted | 2026-10-21 |
| [0605](0605-native-list-methods.md) | Native list methods: `extend`, `remove_at`, `insert`, `pop`, `contains`, `sort`, `sorted` as runtime calls *(delegated)* | Accepted | 2026-10-20 |
| [0802](0802-native-list-queries.md) | Native `sum`, `min`, `max`, `first`, `last`, `index_of`, `swap` on lists and `Set.sorted` *(delegated)* | Accepted | 2026-10-21 |
| [0803](0803-native-map-top-and-set-algebra.md) | Native `Map.top`, set algebra (`union`, `intersect`, `difference`) and set and map comprehensions *(delegated)* | Accepted | 2026-10-21 |
| [0818](0818-native-struct-and-enum-map-values.md) | Native maps with struct and enum values; copies of tables of structs are independent *(delegated)* | Accepted | 2026-10-21 |
| [0735](0735-module-list-constants-are-globals.md) | Module-level list constants get a program global instead of being rebuilt at every use: native wordfreq 0.277 s to 0.037 s *(delegated)* | Accepted | 2026-10-21 |
| [0758](0758-str-split-limit.md) | `s.split(sep, limit)` makes at most `limit` pieces *(delegated)* | Accepted | 2026-10-21 |
| [0772](0772-native-std-modules-in-ail.md) | Standard modules written in AIL compile natively as modules of the program, read from `bootstrap/src/std`; `std.log` builds *(delegated)* | Accepted | 2026-10-21 |
| [0766](0766-native-string-hash-by-words.md) | Native string map keys are hashed eight bytes at a time: `map_hash` 64 to 44 instructions per word *(delegated)* | Accepted | 2026-10-21 |
| [0767](0767-map-first-probe.md) | The native map lookup tries one probe without saved registers, then falls back to the full probe *(delegated)* | Accepted | 2026-10-21 |
| [0770](0770-native-proc-run.md) | Native `proc.run` and `proc.which` on Linux: `clone`, `execve`, pipes and `ppoll`, optional trailing parameters, the `proc.Output` struct *(delegated)* | Accepted | 2026-10-21 |
| [0763](0763-comprehensions-compile-to-loops.md) | Comprehensions compile to loops in the bytecode tier: tensor_ops_loops 0.380 s to 0.214 s *(delegated)* | Accepted | 2026-10-21 |
| [0786](0786-syntax-diagnostic-text-and-fmt-check.md) | The self-hosted front end prints diagnostic help and fixes; `fmt --check` fails on broken sources *(delegated)* | Accepted | 2026-10-21 |
| [0771](0771-native-proc-output-methods.md) | Native `Output.ok()` and `Output.text()`: two inline lowerings on the registered `proc.Output` struct *(delegated)* | Accepted | 2026-10-21 |
| [0791](0791-tuples.md) | Tuples: anonymous pairs and triples as values (designer, resolves OQ-124) | Accepted | 2026-10-21 |
| [0792](0792-tuple-syntax.md) | Tuple syntax: `(A, B)` types, `t.0` elements, `a, b := t`, `for k, v in m` *(delegated)* | Accepted | 2026-10-21 |
| [0793](0793-tuple-patterns.md) | Tuple patterns in `match`; a bare name binds *(delegated)* | Accepted | 2026-10-21 |
| [0794](0794-tuple-library-names.md) | `xs.enumerate()` and `zip(a, b)`; no `m.items()` or `m.pairs()` *(delegated)* | Accepted | 2026-10-21 |
| [0795](0795-tuple-text-and-json.md) | Tuples as text and JSON: `(1, "a")` and arrays *(delegated)* | Accepted | 2026-10-21 |
| [0796](0796-tensor-f32.md) | `Tensor[f32]`: a 32-bit float element type (designer) | Accepted | 2026-10-21 |
| [0799](0799-one-path-spelling-in-tool-output.md) | One path spelling in every tool output: `/` in diagnostics, JSON and `ail api` *(delegated)* | Accepted | 2026-10-21 |
| [0780](0780-fix-failure-in-operand-and-json-num-hint.md) | `ail fix` for a failure inside an operand; `expr.block.2` hint for `Json.num` in an `int` function *(delegated)* | Accepted | 2026-10-21 |
| [0781](0781-stream-output-before-blocking.md) | A task blocking on a child's stream while output arrives is not a `conc.task.7` deadlock *(delegated)* | Accepted | 2026-10-21 |
| [0764](0764-comprehension-if-and-text-len.md) | `if` elements in comprehensions and `len` of text, maps, sets and bytes compile in the tier: -43% on a micro-benchmark *(delegated)* | Accepted | 2026-10-21 |
| [0776](0776-fieldinfo-doc.md) | `FieldInfo.doc` carries a field's `##` comment (integrator choice) | Accepted | 2026-10-21 |
| [0782](0782-fix-text-plus-chains.md) | `ail fix` joins text with interpolation across a `+` chain and around calls with strings *(delegated)* | Accepted | 2026-10-21 |
| [0768](0768-native-string-scans-by-words.md) | Native strings: character counts and separator search a word at a time, interpolation joined in one allocation; `lines_split` -27% instructions *(delegated)* | Accepted | 2026-10-21 |
| [0837](0837-interpolation-with-number-holes-uses-the-builder.md) | Interpolation with a number, `char` or `bool` hole is written into the builder and allocated once: `map_ops` -19%, `lines_split` -11% *(delegated)* | Accepted | 2026-10-21 |
| [0769](0769-map-hash-finalizer.md) | Native string hash: a second multiply as the finalizer, so keys that differ in their high bytes spread (50 to 1.75 probes) *(delegated)* | Accepted | 2026-10-21 |
| [0814](0814-selftest-speed.md) | Selftest speed: native builds on four threads, then parallel test binaries, then one compiler load for many builds (AI, delegated ADR 0076, integrator-approved) | Accepted | 2026-10-21 |
| [0809](0809-fix-contract-keywords.md) | `ail fix` moves `requires result` to `ensures` and unwraps `old()` in `requires` *(delegated)* | Accepted | 2026-10-21 |
| [0817](0817-token-budgets-for-agent-pages.md) | Token budgets for the language card (8,000) and quick reference (12,518) on the five-tokenizer mean; quick-reference additions are paid for by a trim in the same PR; amends 0276 in part | Accepted | 2026-10-21 |
| [0804](0804-native-error-values-are-structs-and-enums.md) | Native error values are ordinary structs and enums *(delegated)* | Accepted | 2026-10-21 |
| [0805](0805-native-error-message-method.md) | The message of an error type is a method *(delegated)* | Accepted | 2026-10-21 |
| [0806](0806-native-typed-else-err.md) | Typed error binding in native `else err` *(delegated)* | Accepted | 2026-10-21 |
| [0815](0815-native-tensors.md) | Native tensors: a runtime object and kernels written in AIL *(delegated)* | Accepted | 2026-10-21 |
| [0783](0783-std-error-families.md) | Std error families: a closed kind list per module, as spec rules | Accepted | 2026-10-21 |
| [0784](0784-std-error-compress-net.md) | Std error families: compress and net client causes | Accepted | 2026-10-21 |
| [0785](0785-native-subset-help-runs-with-ail-run.md) | Every `native.subset.1` help line says `ail run` runs the program | Accepted | 2026-10-21 |
| [0774](0774-load-json-and-print-json.md) | `load_json[T](path)` and `print_json(v)` *(delegated)* | Accepted | 2026-10-21 |
| [0775](0775-bytes-hex-separator.md) | `b.hex(sep)` spaces the byte pairs *(delegated)* | Accepted | 2026-10-21 |
| [0832](0832-native-str-char-cmp-and-char-index-of.md) | Native `.cmp()` on `str` and `char`, `.index_of()` on `List[char]` *(delegated)* | Accepted | 2026-10-21 |
| [0820](0820-driver-level-unsafe.md) | `unsafe driver` manifest level unlocks hardware access through `std.hw`; 64-bit targets only | Accepted | 2026-10-21 |
| [0823](0823-lower-ail-feature-files.md) | `lower.ail` is a core plus feature files with one-line hooks: a native feature lives in its own `lower_*.ail` and adds at most one dispatch line and one state field *(delegated)* | Accepted | 2026-10-21 |
| [0834](0834-native-sized-numbers.md) | Native sized integers are `Ty.Sized(kind)`, held sign- or zero-extended in a register, with trapping conversions *(delegated)* | Accepted | 2026-10-21 |
| [0835](0835-native-raw-pointers-and-hw.md) | Native `*T` is an address in an integer register; `std.hw` lowers to plain loads, stores and fences *(delegated)* | Accepted | 2026-10-21 |
| [0844](0844-native-libc-subset.md) | Native `std.mem` over runtime page blocks and a fixed libc subset for `extern c fn`; other symbols stay `ffi.native.1` *(delegated)* | Accepted | 2026-10-22 |
| [0810](0810-fix-method-placement.md) | `ail fix` moves methods out of `impl` blocks and structs *(delegated)* | Accepted | 2026-10-21 |
| [0765](0765-plain-return-skips-unwind.md) | A `return` in a plain compiled body returns its value directly, without unwinding: binarytrees -1.7% *(delegated)* | Accepted | 2026-10-21 |
| [0807](0807-native-build-passes-derived-methods.md) | `ail build` passes derived methods to the native backend as `gen:impl` sources; `Self` in method signatures *(delegated)* | Accepted | 2026-10-21 |
| [0808](0808-native-prelude-json-lowered-on-demand.md) | Native builds get the prelude's JSON and `Default` modules, lowered only where the program reaches them *(delegated)* | Accepted | 2026-10-21 |
| [0840](0840-native-std-tz-in-the-runtime.md) | Native `std.tz`: a TZif reader and POSIX rules in the runtime, so `std.time.date` builds natively *(delegated)* | Accepted | 2026-10-21 |
| [0830](0830-native-raw-tcp.md) | Native raw TCP: sockets by system calls, handles in a table, `net.NetError` *(delegated)* | Accepted | 2026-10-21 |
| [0821](0821-unsafe-driver-manifest-and-flag.md) | `unsafe driver` in `ail.pkg`, and `--unsafe driver` for a program without one *(delegated)* | Accepted | 2026-10-21 |
| [0822](0822-std-hw-volatile-and-hw-effect.md) | `std.hw`: `at`, volatile methods and fences, and the effect `hw` *(delegated)* | Accepted | 2026-10-21 |
| [0819](0819-native-std-regex-in-ail.md) | Native `std.regex` is an AIL module compiled with the program *(delegated)* | Accepted | 2026-10-21 |
| [0811](0811-fix-for-over-recv.md) | `ail fix` turns `for v in ch.recv()` into `for v in ch` *(delegated)* | Accepted | 2026-10-21 |
| [0827](0827-tensor-softmax.md) | `softmax()` along the last axis (AI, delegated) | Accepted | 2026-10-21 |
| [0831](0831-tensor-from-fn.md) | `tensor.from_fn(shape, \|i\| e)` (AI, delegated) | Accepted | 2026-10-21 |
| [0816](0816-native-codegen-entry-addressing-constants.md) | Native code generation: parameters stay in their arrival registers, scaled addressing for load and store primitives, held constants *(delegated)* | Accepted | 2026-10-21 |
| [0777](0777-args-from-struct.md) | `Opts.parse(...)`: command-line options derived from a struct *(delegated)* | Accepted | 2026-10-21 |
| [0812](0812-fix-ternary.md) | `ail fix` writes `c ? a : b` as `if c then a else b` *(delegated)* | Accepted | 2026-10-21 |
| [0836](0836-native-tls.md) | Native TLS: the in-house client ported to AIL in slices, starting with native `std.hash` *(delegated)* | Accepted | 2026-10-21 |
| [0824](0824-native-loop-list-reuse.md) | Native: reuse lists that do not outlive a loop iteration *(delegated)* | Accepted | 2026-10-21 |
| [0828](0828-native-compress.md) | Native `std.compress`: the Rust codec ported to the runtime, byte for byte *(delegated)* | Accepted | 2026-10-21 |
| [0841](0841-fix-single-case-mistakes.md) | `ail fix` for fn-type `->`, `reshape(2, 3)`, `e.message()` and `\u{..}` in bytes *(delegated)* | Accepted | 2026-10-21 |
| [0829](0829-native-tuples.md) | Native tuples: a kind-4 struct object with one slot per element; `eq.T`, `lt.T` and `copy.T` generated; table keys stay out | Accepted | 2026-10-21 |
| [0838](0838-std-app-native-windows.md) | `std.app`: native windows from a view tree, drawn by a generic host (SwiftUI on macOS) over JSON lines; capability `app` | Accepted | 2026-10-21 |
| [0825](0825-native-ascii-join-chars.md) | Native: an ASCII path for joining characters *(delegated)* | Accepted | 2026-10-21 |
| [0606](0606-win64-calls-to-system-dlls.md) | Win64 calls to system DLL functions: `libsys.NAME` through the PE import table *(delegated)* | Accepted | 2026-10-20 |
| [0607](0607-windows-runtime-guard.md) | `ail build --target x86_64-windows` is refused until the Windows runtime lands *(delegated)* | Accepted | 2026-10-20 |
| [0608](0608-windows-target-and-runtime.md) | The Windows x86-64 target: `target()` is 3, the entry runs the runtime, and output, exit and the heap use kernel32 *(delegated)* | Accepted | 2026-10-20 |
| [0616](0616-native-any-trait-dispatch.md) | Native `any Trait`: a tagged box and a generated dispatcher per method *(delegated)* | Accepted | 2026-10-20 |
| [0826](0826-native-reset-in-place.md) | Native: reset a list in place *(delegated)* | Accepted | 2026-10-21 |
| [0641](0641-native-trap-stack-from-frame-pointers.md) | A native trap prints its stack by walking frame pointers over a call table in the code *(delegated)* | Accepted | 2026-10-21 |
| [0642](0642-native-trap-stack-format.md) | The native stack lines name the function and the call position, and leave out values *(delegated)* | Accepted | 2026-10-21 |
| [0643](0643-inlined-callees-keep-their-frame.md) | A check inlined from a callee keeps the callee's frame and the call that was inlined *(delegated)* | Accepted | 2026-10-21 |
| [0644](0644-native-trap-stack-always-on.md) | The trap stack is always built, with no flag: cost measured *(delegated)* | Accepted | 2026-10-21 |
| [0845](0845-vectorization-order-and-idioms.md) | Vectorization order: idioms first, a runtime fill and copy on both ISAs, `break` loops under a bit-identical rule *(delegated)* | Accepted | 2026-10-21 |
| [0842](0842-mac-first-gate.md) | Gate on the designer's Mac with `tools/gate/mac-gate.sh`; no Linux VM *(designer)* | Accepted (amended by 1577) | 2026-10-22 |
| [0846](0846-native-proc-start-and-macos-proc.md) | Native `proc.start` with streams fed by a poll through the channels' `source` word; `std.proc` on macOS by libSystem `fork` *(delegated)* | Accepted | 2026-10-21 |
| [0855](0855-retire-the-rust-bootstrap.md) | Retire the Rust bootstrap: `ail` is a native AIL program, seeded from private release binaries with a committed SHA-256 *(designer; detail delegated)* | Accepted | 2026-10-22 |
| [0852](0852-native-tls-one-suite-first.md) | Native TLS 1.3 offers ChaCha20-Poly1305 first and lands in checked slices; verification ships with the handshake *(delegated)* | Accepted | 2026-10-22 |
| [0858](0858-native-assert-lowering.md) | `assert` and `assert_eq` lower natively; `@test` stays a rewrite *(delegated)* | Accepted | 2026-10-22 |
| [0864](0864-native-recursive-default-text.md) | A recursive type's default text is a generated function, not an unbounded inline expansion *(delegated)* | Accepted | 2026-10-23 |
| [0848](0848-idle-values-leave-registers-in-loops.md) | Values idle in a loop leave their registers; a checked `mul` result avoids its operands' registers *(delegated)* | Accepted | 2026-10-22 |
| [0850](0850-native-compiler-runs-builtin-derive-generators.md) | The native compiler runs the prelude's derive generators itself, so it needs no `AIL_DERIVED` file *(delegated)* | Accepted | 2026-10-22 |
| [0854](0854-std-app-bitmap-op.md) | `std.app` `Bitmap` op: RGBA pixels in the display list, kept by the host under an id; Garlic sends decoded images once *(delegated)* | Accepted | 2026-10-22 |
| [0839](0839-std-app-text-measure.md) | `std.app` text measure: the host reports advance widths for the app's runs, Garlic lays out with them *(delegated)* | Accepted | 2026-10-22 |
| [0856](0856-native-compiler-runs-user-derive-generators.md) | The native compiler runs user `@derive` generators as a native program, so it needs no interpreter *(delegated)* | Accepted | 2026-10-22 |
| [0861](0861-std-app-inbox.md) | `std.app` inbox: tasks post `external` events into the running app, woken by a channel, not a tick *(delegated)* | Accepted | 2026-10-23 |
| [0859](0859-ail-edit-in-ail.md) | `ail edit` is ported to AIL (`compiler/edit/`), byte-identical to the Rust tool; syntax-only check until the loader lands *(delegated)* | Accepted | 2026-10-23 |
| [0860](0860-ail-fix-machinery-in-ail.md) | The machinery of `ail fix` (edit types, anchor resolution, driver) is ported to AIL (`compiler/fix/`), same fixes and output as the Rust tool *(delegated)* | Accepted | 2026-10-23 |
| [0862](0862-native-mut-cells-and-for-mut-write-through.md) | Native `mut` parameters and `mut self` of value types use cells; `for mut` over scalars writes through *(delegated)* | Accepted | 2026-10-23 |
| [0863](0863-native-std-ui-through-the-app-host.md) | Native `std.ui` and widgets render through the `std.app` host: one window path for edit, pdf and Garlic; Mac first | Accepted | 2026-10-23 |
| [0887](0887-std-app-host-for-linux.md) | `std.app` host for Linux: a GTK 3 program linked dynamically from the system | Accepted | 2026-10-24 |
| [0865](0865-no-double-work.md) | One implementation (native only), one checker (AIL), one Mac gate per batch, generated files once: no double work | Accepted | 2026-10-23 |
| [0868](0868-ai-first-tooling-after-rust-removal.md) | AI-first tooling after Rust removal: `ail ask`, `uhwhatnow?` ranked typed holes, edit impact, native time travel, tool-checked contracts, token-priced diagnostics, native sandbox, live attach; zero cost when unused | Accepted | 2026-10-23 |
| [0869](0869-http-proxy-from-the-environment.md) | HTTP proxies from the environment in the native `std.net` client: `HTTP_PROXY`, `HTTPS_PROXY` through `CONNECT`, `NO_PROXY` | Accepted | 2026-10-23 |
| [0871](0871-native-instrumentation-layer.md) | One native instrumentation layer for coverage and call traces (`AIL_INSTRUMENT`) | Accepted | 2026-10-24 |
| [0872](0872-uhwhatnow-ranked-holes.md) | `uhwhatnow?`, the hole that asks: locals, fields, then calls that fit, best first, eight at most, a fix each | Accepted | 2026-10-24 |
| [0870](0870-native-extern-c-bound-lazily-with-dlopen.md) | A native `extern c fn` outside the libc subset binds lazily with `dlopen` and `dlsym`; libc-only programs stay static | Accepted | 2026-10-24 |
| [0866](0866-native-composite-map-keys.md) | Native maps and sets take struct, tuple, enum and list keys, hashed by the key's shape *(delegated)* | Accepted | 2026-10-23 |
| [0867](0867-native-unique-values-and-drop.md) | Native unique values and `Drop`: ownership flags on the defer machinery *(delegated)* | Accepted | 2026-10-23 |
| [0873](0873-rust-only-features-after-rust-removal.md) | Rust-only features: native record/replay and deterministic scheduler; the bytecode tier goes | Accepted | 2026-10-24 |
| [0874](0874-purity-driven-speed-optimizations.md) | Purity-driven speed optimizations: memoization by cost model, pure-call CSE and hoisting, merging only for speed | Accepted | 2026-10-24 |
| [0875](0875-packed-f32-tensors.md) | Native `Tensor[f32]` stores 4-byte floats (designer) | Accepted | 2026-10-24 |
| [0876](0876-tensor-simd-and-multicore.md) | Tensor kernels use SIMD, then all cores, automatically; deterministic runs stay bit-identical | Accepted | 2026-10-24 |
| [0884](0884-observe-field-and-attach-protocol.md) | `@observe` marks a struct field; attach speaks JSON lines on loopback with a 0600 token file | Accepted | 2026-10-24 |
| [0877](0877-no-downcast-of-any-trait.md) | No downcasting of `any Trait`: an enum is the checked way to hold one of several known types (resolves OQ-094) | Accepted | 2026-10-24 |
| [0880](0880-budgeted-diagnostic-forms.md) | Token-priced diagnostics: one-line and expanded forms under `--budget` (ADR 0868 item 6) | Accepted | 2026-10-24 |
| [0888](0888-std-app-windows-host.md) | `std.app` host for Windows: WinForms and GDI+ in C#, built with the framework csc | Accepted | 2026-10-24 |
| [0883](0883-native-max-steps.md) | Native `--max-steps` on the instrumentation layer | Accepted | 2026-10-24 |
| [0886](0886-native-values-mode.md) | Native `ail run --values`: frame values in a trap | Accepted | 2026-10-24 |
| [0878](0878-screen-model-for-std-app.md) | The screen model: what every std.app program shows, for agents (display list first, pixels for canvas, budgeted queries) | Accepted | 2026-10-24 |
| [0879](0879-observe-and-live-attach.md) | `@observe` and live attach: read-only program state for agents; on in `ail run`, opt-in for `ail build` | Accepted | 2026-10-24 |
| [0891](0891-ail-context-budgeted-pack.md) | `ail context SYM --budget N`: the smallest useful context pack (designer chose; details delegated) | Accepted (built by [1020](1020-ail-context.md)) | 2026-10-24 |
| [0892](0892-tool-functions-mcp-server.md) | `@tool` functions served by `ail serve --mcp` (first slice built by [0986](0986-app-tools-and-attach-mcp.md)) | Accepted (first slice built by [0986](0986-app-tools-and-attach-mcp.md))  | 2026-10-24 |
| [0893](0893-ail-try.md) | `ail try`: check and test a patch in memory | Accepted | 2026-10-24 |
| [0894](0894-effect-changes-in-ail-diff.md) | Effect changes in `ail diff` | Accepted (built by [1024](1024-ail-review.md)) | 2026-10-24 |
| [0895](0895-ail-infer.md) | `ail infer`: suggested `requires` and `ensures` | Accepted (built by [1023](1023-ail-infer-contracts.md)) | 2026-10-24 |
| [0896](0896-ail-test-mutate.md) | `ail test --mutate`: which tests never notice a break | Superseded by 1022 | 2026-10-24 |
| [0897](0897-ail-check-perf.md) | `ail check --perf`: speed hints that share the optimizer's facts | Deferred past 0.1.0 | 2026-10-24 |
| [0898](0898-ail-database-engine.md) | A database engine and its shell, as a showcase program | Deferred past 0.1.0 | 2026-10-24 |
| [0899](0899-ail-media-and-image-editor.md) | A media player or image editor, as a showcase program | Deferred past 0.1.0 | 2026-10-24 |
| [0900](0900-refuse-rust-only-routes.md) | `./ail` refuses `test --native` and `selftest --test` (Rust-only routes) | Accepted | 2026-10-24 |
| [0901](0901-std-toml.md) | `std.toml`: TOML read into the `Json` value *(delegated)* | Accepted | 2026-10-25 |
| [0902](0902-std-bigint.md) | `std.bigint`: integers of any size *(delegated)* | Accepted | 2026-10-25 |
| [0912](0912-list-u16-u32.md) | Native `List[u16]` and `List[u32]` hold two and four bytes per element *(delegated)* | Accepted | 2026-10-25 |
| [0907](0907-list-u8-one-byte.md) | Native `List[u8]` holds one byte per element *(delegated)* | Accepted | 2026-10-25 |
| [0905](0905-std-app-serif-font.md) | `std.app` text family `serif` and Garlic's font-family mapping | Accepted | 2026-10-25 |
| [0906](0906-retire-native-coverage-tracker.md) | The native coverage tracker is retired; its report stays as a snapshot *(delegated)* | Accepted | 2026-10-25 |
| [0904](0904-rust-bootstrap-deleted.md) | The Rust bootstrap is deleted (D5) | Accepted | 2026-10-25 |
| [0903](0903-ail-new.md) | `ail new NAME`: a project scaffold *(delegated)* | Accepted | 2026-10-25 |
| [0881](0881-ail-ask.md) | `ail ask`: semantic questions (who writes a field, what calls a function, which effects reach it) answered from the checker's graph | Accepted | 2026-10-24 |
| [0882](0882-edit-impact.md) | Edit impact: which tests and effects an edit touches (`ail edit --impact`, `ail ask --affected`, `ail test --affected`) | Accepted | 2026-10-24 |
| [0885](0885-contracts-checked-by-fuzzing.md) | Contracts checked by fuzzing: `ail test --contracts` gives a counterexample for a failing `requires` or `ensures` | Accepted | 2026-10-24 |
| [0890](0890-optimizer-roadmap-to-match-c.md) | Optimizer roadmap to match C at -O2/-O3: allocation, register allocation, inlining, loop opts, range analysis, auto-vectorization, maps, tail calls; speed-only per ADR 0874 *(delegated)* | Accepted | 2026-10-24 |
| [0908](0908-apps-in-their-own-repositories.md) | The apps (Garlic, Garlic Press, ail-edit, Clove) live in their own private AGPL-3.0 repositories; ail holds the language only | Accepted | 2026-10-25 |
| [0909](0909-ail-verify-diff.md) | `ail verify --diff`: proved, tested, unverified and new failures for a change | Accepted | 2026-10-25 |
| [0910](0910-test-bundle-failure.md) | `ail test --bundle-failure`: one file that reproduces a failing test | Accepted | 2026-10-25 |
| [0911](0911-default-automatic-parallel-loops.md) | Native code runs proven independent loops in parallel by default, past a work threshold | Accepted | 2026-10-25 |
| [0913](0913-http2-client-over-alpn.md) | An HTTP/2 client over ALPN in the native `std.net` *(delegated)* | Accepted | 2026-10-26 |
| [0914](0914-automatic-fork-join-of-independent-calls.md) | Run independent pure calls in a straight-line block as a fork-join, when each is worth it | Accepted | 2026-10-26 |
| [0915](0915-http-retry-any-method-on-stale-pooled-connection.md) | The HTTP client resends any method once when a pooled connection dies before a response byte | Accepted | 2026-10-26 |
| [0916](0916-agent-end-to-end-benchmark.md) | Agent end-to-end benchmark: the same model builds and fixes software in AIL and in C, with logged debug rounds and oracle-generated cases *(delegated)* | Accepted (harness on main; full runs pending) | 2026-10-26 |
| [0917](0917-ail-task-protocol.md) | `ail task`: start, status, verify and finish one change with a recorded base and a stated next step *(delegated)* | Accepted | 2026-10-26 |
| [0918](0918-ail-mcp-compiler-tools.md) | `ail mcp`: the compiler's own tools (check, test, ask, impact, context, edit, fix, explain, api, review, task; amended 2026-11-10) as an MCP server on stdio *(delegated)* | Accepted | 2026-10-26 |
| [0919](0919-attach-input-opt-in.md) | `ail run --attach-input`: an opt-in `input` request so an agent can click and type in a running app | Accepted | 2026-10-26 |
| [0920](0920-replay-shrink.md) | `ail replay --shrink`: the smallest recording that still fails the same way | Accepted | 2026-10-26 |
| [0921](0921-replay-probes.md) | Probes: `--at FILE:LINE --show a,b` prints chosen values each time a line runs | Accepted | 2026-10-26 |
| [0923](0923-struct-scalar-replacement.md) | Native: scalar replacement of struct objects that stay in one function, and inlining of constructors *(delegated)* | Accepted | 2026-10-26 |
| [0924](0924-ship-the-tz-database.md) | Ship the IANA tz database with AIL, so zones give the same answers on every OS | Accepted | 2026-10-27 |
| [0925](0925-windows-release-gate.md) | Windows: the full gate green before each release | Accepted | 2026-10-27 |
| [0926](0926-c-header-import-subset.md) | `use c "header.h"`: a subset C header reader that writes `pub extern c fn` declarations *(delegated)* | Accepted | 2026-10-28 |
| [0927](0927-fs-scan.md) | `fs.scan`: one bulk walk with allocated size, inode and kind *(delegated)* | Accepted | 2026-11-04 |
| [0928](0928-fs-volume.md) | `fs.volume`: total and free bytes of a volume *(delegated)* | Accepted | 2026-11-04 |
| [0929](0929-fs-read-range-trash.md) | `fs.read_range` and `fs.trash`: partial reads and recoverable delete *(delegated)* | Accepted | 2026-11-04 |
| [0930](0930-std-app-progress-events.md) | `std.app` progress events for long jobs | Accepted | 2026-11-04 |
| [0931](0931-std-app-canvas-hover.md) | `std.app` canvas hover events | Accepted | 2026-11-04 |
| [0932](0932-std-app-click-count-and-menus.md) | `std.app` click count and context menus | Accepted | 2026-11-04 |
| [0933](0933-std-app-alpha-fill.md) | `std.app` translucent fills | Accepted | 2026-11-04 |
| [0934](0934-promote-struct-fields-in-loops.md) | Native: struct fields kept in registers across loops: measured no gain, not merged *(delegated)* | Rejected | 2026-11-05 |
| [0935](0935-split-live-ranges-at-loops.md) | Native: live-range splitting at call-free loops: measured no gain, not merged *(delegated)* | Rejected | 2026-11-05 |
| [0936](0936-native-map-key-cache.md) | Native string-keyed maps cache keys by object, and an insert reuses the missed probe's hash *(delegated)* | Accepted | 2026-11-04 |
| [0937](0937-grid-flat-2d-list.md) | `Grid[T]`: a flat 2-D list in the prelude, indexed `g[i, j]` *(delegated)* | Accepted | 2026-11-04 |
| [0938](0938-auto-parallel-push-builder-loops.md) | Run push-builder loops on the pool: one push per iteration, chunks joined in order *(delegated)* | Accepted | 2026-11-04 |
| [0939](0939-match-jump-tables.md) | Native: `match` through a jump table, with the dispatch repeated in each arm *(delegated)* | Accepted | 2026-11-04 |
| [0940](0940-inliner-cost-model.md) | Native: inlining functions that call others, by a call-graph cost model *(delegated)* | Accepted | 2026-11-05 |
| [0941](0941-data-range-loop-guards.md) | Native: data-range guards for loop nests, and ikj interchange of reduction nests *(delegated)* | Accepted | 2026-11-04 |
| [0942](0942-user-loop-vector-kernels.md) | Native: vector kernels for swapped reduction nests (ADR 0845 stage 3, first step) *(delegated)* | Accepted | 2026-11-04 |
| [0943](0943-per-thread-allocation-caches.md) | Native: per-thread allocation caches once the pool exists, so allocation takes no lock after a parallel loop *(delegated)* | Accepted | 2026-11-04 |
| [0944](0944-parallel-gc-marking.md) | Native: the parked threads help mark on heaps of 32 MB and more *(delegated)* | Accepted | 2026-11-04 |
| [0945](0945-vector-escape-loops.md) | Native: vector kernel for escape-time loops, mandelbrot-style (ADR 0845 stage 2) *(delegated)* | Accepted | 2026-11-05 |
| [0946](0946-adaptive-thread-pool.md) | Native: a pool sized to every core (up to 64), and each region uses the workers its work repays *(delegated)* | Accepted | 2026-11-05 |
| [0949](0949-std-audio.md) | std.audio: sound as data, devices through a host program *(delegated)* | Accepted | 2026-11-05 |
| [0954](0954-const-generics.md) | Const generics: `int` parameters on types and functions (`struct Vec[T, const N int]`), by monomorphisation *(delegated)* | Accepted | 2026-11-05 |
| [0955](0955-custom-hash-names-fields.md) | Custom hashing: `impl Hash` names the fields that take part (amends 0133, resolves OQ-042) | Accepted | 2026-11-05 |
| [0956](0956-std-gfx-frame-loop.md) | `std.gfx`: the frame loop for real-time programs (key-up, vsync, `Input` snapshots) *(delegated)* | Accepted | 2026-11-05 |
| [0957](0957-shared-surface-transport.md) | Shared-surface transport for `std.gfx` (no JSON on the hot path) *(delegated)* | Accepted | 2026-11-05 |
| [0958](0958-gpu-compute-first.md) | SPIR-V and MSL compute first, then rendering *(delegated)* | Superseded by 1073 | 2026-11-05 |
| [0959](0959-std-crypto.md) | std.hash and std.crypto: in-house, constant-time, vector-checked primitives; HMAC-SHA-384/512 first *(delegated)* | Accepted | 2026-11-05 |
| [0965](0965-generators.md) | Generators: `yield` in a function returning `Seq[T]`, lowered to a state machine *(delegated)* | Superseded by 1073 | 2026-11-05 |
| [0966](0966-ail-lsp-language-server.md) | `ail lsp`: the semantic API as a language server on stdio *(delegated)* | Accepted | 2026-11-05 |
| [0967](0967-sanitizers.md) | Sanitizers: `ail sanitize` finds schedule-dependent results; leak and unsafe-race checks staged *(delegated)* | Accepted | 2026-11-05 |
| [0968](0968-aarch64-windows-target.md) | Native: the aarch64-windows target *(delegated)* | Deferred past 0.1.0 (experimental: compile-only, unverified) | 2026-11-05 |
| [0969](0969-leak-report.md) | The leak report: `ail leak` shows growth by kind and retention by root on the GC heap *(delegated)* | Accepted | 2026-11-06 |
| [0950](0950-c-abi-exports.md) | C ABI exports: `pub export c fn` and `ail header` *(delegated)* | Accepted (library output deferred) | 2026-11-06 |
| [0952](0952-layout-c-structs.md) | `@layout(c)` structs: raw memory behind `*P`, not GC objects *(delegated)* | Deferred | 2026-11-08 |
| [0971](0971-std-app-file-chooser.md) | `std.app` native file and folder chooser *(delegated)* | Accepted | 2026-11-06 |
| [0972](0972-windows-system-zone.md) | Windows system zone: map the Windows zone ID to its IANA name *(delegated)* | Accepted | 2026-11-07 |
| [0973](0973-std-ui-layout-and-more-widgets.md) | `std.ui.widgets`: layout on `Rect`, Label, Checkbox, RadioGroup, ProgressBar, Tabs *(delegated)* | Accepted | 2026-11-07 |
| [0974](0974-flac-decoding.md) | std.audio: decode FLAC in AIL, amends ADR 0949 *(delegated)* | Accepted | 2026-11-07 |
| [0975](0975-library-entry-rule.md) | Library entry: lazy runtime init, caller stack as GC root, serialised first slice *(delegated)* | Accepted | 2026-11-07 |
| [0976](0976-public-release-and-seed-trust.md) | Public release and seed trust: designer-built seeds, hash-pinned in the tree, self-reproducible | Accepted | 2026-11-07 |
| [0977](0977-fs-attributes.md) | `std.fs` gets `mode`, `set_mode`, `set_modified`, `read_link`, `symlink`, `truncate` and `write_at`, for archivers *(delegated)* | Accepted | 2026-11-07 |
| [0978](0978-std-app-paste-event.md) | `std.app`: a canvas `paste` event with the system clipboard's text *(delegated)* | Accepted | 2026-11-07 |
| [0979](0979-gfx-windows-publish-attach.md) | `std.gfx` windows publish the attach socket (`gfx.watch.run`, `App.shown`) *(delegated)* | Accepted | 2026-11-07 |
| [0980](0980-windows-c-calls.md) | Native C calls on Windows: `LoadLibraryA`, `GetProcAddress` and the Win64 convention *(delegated)* | Accepted | 2026-11-07 |
| [0981](0981-std-app-edge-mode.md) | `std.app` edge mode: the app draws into the title bar, with the window controls' insets and `drag`/`zoom` lines *(delegated)* | Accepted | 2026-11-07 |
| [0982](0982-std-app-clipboard-line.md) | `std.app` clipboard line: an app puts text on the system clipboard through `lines()` *(delegated)* | Accepted | 2026-11-08 |
| [1031](1031-variadic-c-calls.md) | Variadic C calls: `extern c fn f(a, ...)` with the platform's convention *(delegated)* | Accepted | 2026-11-09 |
| [0983](0983-std-app-mouse-down-up.md) | `std.app` `down` and `up` events with pointer capture, for drag selection *(delegated)* | Accepted | 2026-11-08 |
| [0985](0985-gfx-gamepad-input.md) | `std.gfx` gamepad input: `Input.pads`, the `pad` event, GameController on the Mac *(delegated)* | Accepted | 2026-11-08 |
| [0986](0986-app-tools-and-attach-mcp.md) | `@tool` methods: typed actions a running app offers agents (`tools`, `call` behind `--attach-input`), and `ail attach mcp` *(delegated)* | Accepted | 2026-11-08 |
| [0987](0987-auto-parallel-inner-loops.md) | Native: a proven loop inside a loop run in order may go to the pool (amends 0911) *(delegated)* | Accepted | 2026-11-08 |
| [0984](0984-std-app-font-op.md) | `std.app` `Font`: web fonts in the display list, kept by the host under an id | Accepted | 2026-11-08 |
| [0988](0988-std-media-webm.md) | `std.media.webm`: WebM and Matroska demuxing in AIL, fed in pieces for Media Source Extensions *(delegated)* | Accepted | 2026-11-08 |
| [0989](0989-std-video-vp9.md) | `std.video.vp9`: a VP9 profile 0 decoder in AIL, I420 frames and RGBA *(delegated)* | Accepted | 2026-11-08 |
| [0990](0990-std-audio-opus.md) | `std.audio.opus`: an Opus decoder in AIL, CELT first, then SILK and hybrid *(delegated)* | Accepted | 2026-11-08 |
| [0992](0992-fs-scan-count.md) | `fs.scan_count`: entries and bytes every scan has listed so far, for a live progress bar *(delegated)* | Accepted | 2026-11-08 |
| [0993](0993-audio-streaming-output.md) | std.audio.device: streaming output with a played-frames clock, amends ADR 0949 *(delegated)* | Accepted | 2026-11-08 |
| [0994](0994-overflow-facts-in-multi-exit-loops.md) | Native: drop overflow checks that bounds and index uses rule out, in loops that leave in more than one place *(delegated)* | Accepted | 2026-11-08 |
| [0996](0996-try-recv-and-group-fields.md) | `try_recv`, `recv_for`, and a `TaskGroup` field of a `unique` struct *(delegated)* | Accepted | 2026-11-08 |
| [1007](1007-std-io-write-bytes.md) | `io.write_bytes`: raw bytes to standard output *(delegated)* | Accepted | 2026-11-09 |
| [1008](1008-std-app-appearance.md) | `std.app`: an `appearance` event (`dark` or `light`) after start and on every system change *(delegated)* | Accepted | 2026-11-09 |
| [1009](1009-readiness-io.md) | Readiness I/O: `epoll` and `kqueue` sets for the HTTP server's parked connections *(delegated)* | Accepted | 2026-11-09 |
| [1010](1010-c-header-constants-enums-fnptr.md) | C header import breadth: `#define` constants, enums and function-pointer types *(delegated)* | Accepted | 2026-11-09 |
| [1011](1011-os-signals.md) | `os.signals`: SIGINT, SIGTERM, SIGHUP, SIGQUIT and SIGWINCH as a `Channel[str]`; the Windows console Ctrl-C handler *(delegated)* | Accepted | 2026-11-09 |
| [1005](1005-std-app-font-family-list.md) | `std.app` font-family lists: the host measures and draws in the first installed family and says which *(delegated)* | Accepted | 2026-11-08 |
| [1012](1012-std-term.md) | `std.term`: raw mode, key, mouse and resize events, the alternate screen and colours, in AIL over libc *(delegated)* | Accepted | 2026-11-09 |
| [1015](1015-user-fuzzing.md) | Coverage-guided fuzzing of user code: `ail test --fuzz NAME` with a corpus directory *(delegated)* | Accepted | 2026-11-09 |
| [1016](1016-fs-map.md) | `fs.map`: a read-only memory-mapped `bytes` view of a file *(delegated)* | Accepted | 2026-11-09 |
| [1017](1017-std-app-screen-size-and-scale.md) | `std.app` reports the display's size and scale on `start` and `resize` *(delegated)* | Accepted | 2026-11-09 |
| [1018](1018-task-set-threads.md) | `task.threads()` and `task.set_threads(n)`: the pool's cap at run time *(delegated)* | Accepted | 2026-11-09 |
| [1019](1019-ail-merge-driver.md) | `ail merge`: a git merge driver that merges `.ail` files by declaration; `--check` reports semantic conflicts *(delegated)* | Accepted | 2026-11-09 |
| [1020](1020-ail-context.md) | `ail context`: a token-budgeted bundle for an edit; amends ADR 0891 *(delegated)* | Accepted | 2026-11-09 |
| [1021](1021-perf-explain.md) | `ail perf --explain FN FILE`: per-loop optimisation remarks (bounds checks, vector kernels, parallel verdict, calls left) with rule and fix *(delegated)* | Accepted | 2026-11-09 |
| [1022](1022-mutation-testing.md) | Mutation testing: `ail test --mutate [--max N]` reports the changes no test notices *(delegated)* | Accepted | 2026-11-09 |
| [1023](1023-ail-infer-contracts.md) | `ail infer --contracts`: proposed `requires` and `ensures` from test calls; amends ADR 0895 *(delegated)* | Accepted | 2026-11-09 |
| [1024](1024-ail-review.md) | `ail review BASE..HEAD`: a semantic summary of a change in one budgeted report; amends ADR 0894 *(delegated)* | Accepted | 2026-11-09 |
| [1032](1032-std-app-vector-ops.md) | `std.app` vector ops: `Round`, `Poly`, `Line` *(delegated)* | Accepted | 2026-11-09 |
| [1033](1033-std-app-inset-right.md) | `std.app` edge mode: `inset_right` for window controls at the top-right (Windows, Linux); amends ADR 0981 *(delegated)* | Accepted | 2026-11-09 |
| [1034](1034-std-app-text-placement.md) | `std.app` text placement and `sans_line`; Windows font table *(delegated)* | Accepted | 2026-11-09 |
| [1421](1421-std-app-spaced-text-and-rounded-clip.md) | `std.app`: `StrSpaced` (letter-spacing) and `ClipRound` (per-corner radii), both added to the old wire kinds *(delegated)* | Accepted | 2026-11-30 |
| [1405](1405-std-app-window-size.md) | `std.app`: optional `App.size()` asks for the initial window size; `AIL_APP_SIZE` and `AIL_APP_SHOT` for tests *(delegated)* | Accepted | 2026-11-30 |
| [1035](1035-v0-1-0-freeze-and-release-candidate.md) | v0.1.0: freeze after the lanes in flight, one release candidate gated on three hosts | Accepted | 2026-11-09 |
| [1037](1037-no-downcast-of-any-trait.md) | No downcasting of `any Trait` | Accepted | 2026-10-24 |
| [1043](1043-versions-tags-changelog.md) | Pre-1.0 versions, release tags and the changelog *(delegated)* | Accepted | 2026-11-09 |
| [1044](1044-windows-gfx-surface-mapping.md) | `std.gfx` on Windows: the shared surface is a named file mapping, `vsync` after `DwmFlush`, XInput gamepads; amends ADR 0957 *(delegated)* | Accepted | 2026-11-10 |
| [1045](1045-attach-listener-on-windows.md) | The attach listener on Windows: `%TEMP%` discovery directory, and the listener stops when the window closes *(delegated)* | Accepted | 2026-11-10 |
| [1046](1046-agent-kit-in-ail-new.md) | `ail new` writes an agent kit: `AGENTS.md` and `.mcp.json`, `--no-agent` to skip *(delegated)* | Accepted | 2026-11-10 |
| [1047](1047-ail-check-fix.md) | `ail check --fix`: repair, then check, in one command *(delegated)* | Accepted | 2026-11-10 |
| [1048](1048-task-ledger.md) | The task ledger: `ail task` measures itself *(delegated)* | Accepted | 2026-11-10 |
| [1049](1049-x86-64-allocates-rdx-and-r11.md) | x86-64 allocates rdx and r11; divisions keep other values out of rdx; amends ADR 0385 *(delegated)* | Accepted | 2026-11-10 |
| [1050](1050-dominated-checks-and-field-alias-classes.md) | Drop checks a dominating check already passed; field stores forget one offset *(delegated)* | Accepted | 2026-11-10 |
| [1051](1051-core-card-and-std-lookup.md) | Core card, `ail card` and `ail ask std` *(delegated)* | Accepted | 2026-11-10 |
| [1052](1052-change-certificate.md) | Change certificate: `ail verify --diff --attest` and `--check` *(delegated)* | Accepted | 2026-11-10 |
| [1054](1054-ail-edit-refactors.md) | `ail edit` refactors: `change_sig`, `extract` and `move` *(delegated)* | Accepted | 2026-11-10 |
| [1055](1055-contracts-proved-by-interval-facts.md) | Prove contracts from interval facts and drop the proved checks; `ail prove` *(delegated)* | Accepted | 2026-11-10 |
| [1056](1056-warm-ail-mcp.md) | Keep `ail mcp` warm: direct native calls and a memo of unchanged read-only calls; amends ADR 0918 *(delegated)* | Accepted | 2026-11-10 |
| [1057](1057-ail-help.md) | `ail help`, `--help` and a real no-argument usage; JSON for agents *(delegated)* | Accepted | 2026-11-11 |
| [1058](1058-ail-on-path-and-doctor.md) | `ail` works from PATH through symlinks; `ail doctor` and `ail doctor --path` *(delegated)* | Accepted | 2026-11-11 |
| [1059](1059-no-unix-tools-in-shipped-commands.md) | Shipped commands run no Unix program; `fs.temp_dir` and `fs.make_temp_dir` *(delegated)* | Accepted | 2026-11-11 |
| [1061](1061-known-list-lengths.md) | Native: lists built to a known count check against that count *(delegated)* | Accepted | 2026-11-11 |
| [1062](1062-version-multi-exit-loops.md) | Native: version counted loops that leave in more than one place, and drop the checks on `xs[a + i]` *(delegated)* | Accepted | 2026-11-11 |
| [1063](1063-function-wide-value-ranges.md) | Native: function-wide value ranges drop checks and fold comparisons they decide *(delegated)* | Accepted | 2026-11-12 |
| [1064](1064-reserve-256-mib-ahead-of-push-loops.md) | Native: reserve up to 256 MiB of list elements ahead of a push loop *(delegated)* | Accepted | 2026-11-11 |
| [1065](1065-goals-c-parity-ai-first.md) | Aim for speed equal to C and AI-first features ahead of the market; accept more tokens *(designer)* | Accepted | 2026-11-11 |
| [1066](1066-pair-adjacent-float-operations.md) | Native: pair adjacent float element operations into two-lane vector operations (`Vec2`, native.vec.3) *(delegated)* | Accepted | 2026-11-12 |
| [1067](1067-closures.md) | Function literals that copy their locals, failing function values, and `any`/`all`/`find`/`filter`/`map`/`group_by` *(delegated)* | Accepted | 2026-11-12 |
| [1068](1068-std-error-kinds-are-enums.md) | The kinds of the standard library's errors are enums; a string compared with an enum gets a fix *(designer; details delegated)* | Accepted | 2026-11-12 |
| [1069](1069-nested-match-patterns.md) | Nested patterns in variant fields, checked as a pattern matrix *(delegated)* | Accepted | 2026-11-12 |
| [1070](1070-bit-operators.md) | Bit operators `& \| ^ ~ << >>` as sugar for the `int` methods; mixing needs parentheses; supersedes ADR 0465 *(delegated)* | Accepted | 2026-11-12 |
| [1071](1071-streaming-file-handles.md) | `std.file` Reader and Writer (unique, flush on drop) over `std.fs`; `io.read_exact`; resolves OQ-141 *(delegated)* | Accepted | 2026-11-12 |
| [1072](1072-scoped-runtime-capabilities.md) | `--allow`: scoped capabilities (paths, hosts, programs, variables) checked at run time; amends ADR 0165 *(delegated)* | Accepted | 2026-11-12 |
| [1073](1073-generators-and-user-iteration.md) | Generators, `Seq[T]` and `for` over any type with `next(mut self) T?` *(delegated)* | Accepted | 2026-11-12 |
| [1074](1074-c-structs-by-value-and-callbacks.md) | C structs by value and C callbacks: plain structs copied in the platform layout, callbacks are named functions; amends ADR 0952 *(delegated)* | Accepted | 2026-11-12 |
| [1075](1075-test-filter-and-fixtures.md) | `ail test --filter` and `--list`, and `@fixture` / `@needs` test fixtures *(delegated)* | Accepted | 2026-11-12 |
| [1076](1076-struct-field-defaults.md) | Struct field defaults `name Type = value`, plain constants only *(delegated)* | Accepted | 2026-11-12 |
| [1077](1077-decision-order-ai-understanding-first.md) | Delegated decisions: AI understanding first, human readability second, then speed, then tokens *(designer)* | Accepted | 2026-11-12 |
| [1078](1078-error-union-member-matching.md) | `match err` on an error union takes member types and their variants, narrows the name, and must cover every member *(designer; details delegated)* | Accepted | 2026-11-12 |
| [1079](1079-keep-loop-elements-in-registers.md) | Native: keep elements a loop assigns at an unchanging index in registers *(delegated)* | Accepted | 2026-11-12 |
| [1080](1080-one-guard-per-list-for-bounded-indexes.md) | Native: one guard test per list for indexes bounded by the counted loops around *(delegated)* | Accepted | 2026-11-12 |
| [1081](1081-formatter-writes-self.md) | The formatter writes `self.` before a bare member | Accepted | 2026-11-12 |
| [1082](1082-discarded-result-is-an-error.md) | A call whose value is thrown away and that does nothing else is an error (`eff.use.1`) | Accepted | 2026-11-12 |
| [1083](1083-ail-ask-answers-honestly.md) | `ail ask` answers honestly: built-in methods, a minimum score, misses with a hint, `ail ask how` *(delegated)* | Accepted | 2026-11-12 |
| [1084](1084-language-version-line-in-ail-pkg.md) | A language version line in `ail.pkg` and a `fix --migrate` hook *(delegated)* | Accepted | 2026-11-12 |
| [1085](1085-keywords-as-member-names.md) | Keywords as field, member, label and method names *(delegated)* | Accepted | 2026-11-13 |
| [1086](1086-heap-and-deque.md) | `Heap[T]` and `Deque[T]` in the prelude *(delegated)* | Accepted | 2026-11-12 |
| [1087](1087-std-papercuts.md) | Std papercuts: `assert(c, msg)`, `assert_err`, `assert_near`, format specs `08` `b` `,` `+` `e` *(delegated)* | Accepted | 2026-11-13 |
| [1088](1088-while-binding.md) | `while name := e` loops while a value is present *(delegated)* | Accepted | 2026-11-12 |
| [1089](1089-caps-attribute-on-functions.md) | `@caps(LIST)` limits a function to the listed capabilities *(delegated)* | Accepted | 2026-11-12 |
| [1090](1090-std-yaml.md) | `std.yaml`: the common subset of YAML read into the `Json` value *(delegated)* | Accepted | 2026-11-13 |
| [1091](1091-std-mcp-client.md) | `std.mcp`: a client for MCP servers over stdio *(delegated)* | Accepted | 2026-11-12 |
| [1092](1092-foreign-habit-diagnostics.md) | Rust, Go and TypeScript habits get an AIL message and a fix; `${` in a string is an error *(delegated)* | Accepted | 2026-11-13 |
| [1093](1093-tojson-maps-optionals.md) | `ToJson` on `Map[K, V]` and `T?` without an `impl` block *(delegated)* | Accepted | 2026-11-13 |
| [1094](1094-local-functions.md) | Named local functions: `fn name(...)` inside a body copies the locals it names, can recurse and is a value *(delegated)* | Accepted | 2026-11-13 |
| [1095](1095-else-leave-as-block-tail.md) | `e else return ...`, `else break` or `else continue` as a block's last statement gives `e`'s value (`err.else.7`) *(delegated)* | Accepted | 2026-11-13 |
| [1096](1096-x64-jumps-inside-32-byte-lines.md) | Native x86-64: keep jumps inside 32-byte lines *(delegated)* | Accepted | 2026-11-13 |
| [1097](1097-faster-gates.md) | Faster gates: `NAME@K/N` shards, one process per runnable spec fence, stage 1 in the pool, `--failed` rerun, fast `run` on Windows *(delegated)* | Accepted | 2026-11-13 |
| [1098](1098-std-kv.md) | `std.kv`: a key-value store in one file with a crash-safe log; `fs.sync` *(delegated)* | Accepted | 2026-11-13 |
| [1099](1099-collection-vocabulary.md) | One collection vocabulary: `fold`, `count(f)`, `flat_map` and the rest on every collection *(delegated)* | Accepted | 2026-11-13 |
| [1100](1100-sandboxed-tests.md) | `ail test` sandboxes each test; `@needs(net)`, `@needs(proc)`, `@needs(fs)` lift it; `--allow all` *(delegated)* | Accepted | 2026-11-13 |
| [1101](1101-test-stubs.md) | `std.test` stubs for files, variables, the clock and HTTP in tests *(delegated)* | Accepted | 2026-11-13 |
| [1102](1102-select-statement.md) | `select` waits on several channel operations; first ready arm in order, `after`, `closed` *(delegated)* | Accepted | 2026-11-13 |
| [1103](1103-distinct-types.md) | Distinct types `type UserId = int`: nominal, erased to the base in native code *(delegated)* | Accepted | 2026-11-13 |
| [1104](1104-default-parameters.md) | Default parameter values `name Type = value`, passed by name *(delegated)* | Accepted | 2026-11-13 |
| [1105](1105-scoped-caps-in-manifests-and-review.md) | Scoped capabilities in `ail.pkg` (`caps fs.read=./data`) give a run its policy; `ail review` reports widened scopes *(delegated)* | Accepted | 2026-11-13 |
| [1106](1106-struct-patterns.md) | Struct patterns and fields matched by name *(delegated)* | Accepted | 2026-11-13 |
| [1107](1107-labeled-break-continue.md) | Labeled loops: `outer: for`, `break outer`, `continue outer` *(delegated)* | Accepted | 2026-11-13 |
| [1108](1108-grammar-file.md) | `docs/spec/grammar.ebnf`, the whole grammar, checked against the tree by `tools/check-grammar.py` *(delegated)* | Accepted | 2026-11-13 |
| [1109](1109-check-means-build.md) | What `ail check` accepts the native build builds: a generated method-by-element-type matrix and the `native_matrix` gate suite *(delegated)* | Accepted | 2026-11-13 |
| [1110](1110-language-card-budget-16000.md) | The language card budget is 16,000 tokens (core about 3,000); coverage is checked by a docs-gate script, and `llms-full.txt` holds the card and how-tos *(designer)* | Accepted | 2026-11-13 |
| [1111](1111-checkbench.md) | checkbench: `ail check` measured against one injected mistake per copy of the corpus and examples, floors in the gate suite `checkbench` *(delegated)* | Accepted | 2026-11-13 |
| [1112](1112-check-one-pass-and-fuzz.md) | `ail check` reports everything in one pass, and a checker fuzz guards it *(delegated)* | Accepted | 2026-11-13 |
| [1113](1113-check-output-for-agents.md) | `ail check` output for agents: `ok` line, `next:` on each error, JSON schema and summary record, exit statuses *(delegated)* | Accepted | 2026-11-13 |
| [1115](1115-windows-short-parallel-regions.md) | Windows: after two parallel regions in a row that end within 40 ms, loops the compiler chose run in order (waiters poll there) *(delegated)* | Accepted | 2026-11-14 |
| [1116](1116-verify-evidence-categories.md) | `ail verify` names its evidence (checked, contracts, tested states, unverified); certificate 2 records environment and inputs *(delegated)* | Accepted | 2026-11-15 |
| [1117](1117-api-contract-tests.md) | Contract tests for the semantic API: positions, fix `expect` and `ail edit` `span`, `--refs` `complete`, MCP -32600 *(delegated)* | Accepted | 2026-11-15 |
| [1118](1118-bench-attribution-stress-gates-crypto-vectors.md) | 0.1.1 evidence: benchmark median, spread and single-thread column; gate suites `ffi_abi` and `stress`; Wycheproof vectors and a timing test for the in-house crypto *(delegated)* | Accepted | 2026-11-15 |
| [1119](1119-never-return-type.md) | `never`: the result type of a function that never returns; `n := s.to_int() else usage()` compiles *(designer)* | Accepted | 2026-11-15 |
| [1120](1120-one-line-if-elif.md) | The one-line `if` takes `elif d then e` arms before its `else`; `else if` stays a nested one-line `if` | Accepted | 2026-11-15 |
| [1121](1121-locals-may-shadow-functions-and-modules.md) | A local may hide a function, an imported module or (in a method) a field until its block ends; types, traits and constants stay errors *(designer)* | Accepted | 2026-11-15 |
| [1122](1122-key-function-errors-agree.md) | Key functions: `by: \|x T\| key` accepted; no `type.fn.4` after a failed receiver; each `expr.key.1` error names what is wrong *(delegated)* | Accepted | 2026-11-15 |
| [1123](1123-ail-ask-std-answers-in-one-step.md) | `ail ask std` answers in one step: a description line per answer, std sources in the index, a synonym table, a stricter `ail ask how` match *(delegated)* | Accepted | 2026-11-15 |
| [1124](1124-arithmetic-operator-traits.md) | Arithmetic operator traits `Add`, `Sub`, `Mul`, `Div`, `Rem`, `Neg` for any struct or enum; `BigInt` implements them, `Ord` and `ToStr` | Accepted | 2026-11-15 |
| [1125](1125-methods-agents-guess.md) | Guessed methods: `xs.slice(a, b)`/`slice(a)`, `s.slice(a)`, `set.to_list()`; fixes for `unwrap`/`unwrap_or`/`expect` and set `keys()`, help for map `insert`/`set` *(delegated)* | Accepted | 2026-11-15 |
| [1126](1126-std-modules-in-ail-without-use.md) | The standard modules written in AIL are in scope without `use` too, loaded when a file names one; parts of another module keep `use` *(delegated)* | Accepted | 2026-11-15 |
| [1128](1128-else-block-after-assignment.md) | `x = e else` accepts an indented block (`target = tmp` after `tmp := e else`) *(delegated)* | Accepted | 2026-11-15 |
| [1129](1129-str-errors.md) | `T ! str`: a function may fail with text; any `str` returned is the failure, `?` passes any error on as text, `else e` binds a `str` *(designer, details delegated)* | Accepted | 2026-11-15 |
| [1130](1130-certain-fixes-applied-by-check.md) | `ail check`, `build`, `run` and `test` write certain fixes (another language's spelling of an AIL form) into the file and go on; `--no-fix`, `AIL_FIX=0` | Accepted | 2026-11-15 |
| [1133](1133-map-literal-first-use.md) | `mut m := {}` is typed by `m.get_or(k, d)` as a first use; `m.contains(k)` before the first store waits for it *(delegated)* | Accepted | 2026-11-15 |
| [1134](1134-entry-copy-warning.md) | Warning `expr.bind.15`: a `mut` copy of a map or list entry that is changed and never stored back or read *(delegated)* | Accepted | 2026-11-15 |
| [1135](1135-self-read-store-and-text-failure-fixes.md) | `{}` typed by a store that reads it (`m[k] = (m.get(k) else 0) + n`); `T ! str`: certain `return` before a `str` tail, one err.str.4 for `! str` meant as no result; `_ := ` for a statement `else`; amends 1129, 1130 *(delegated)* | Accepted | 2026-11-17 |
| [1136](1136-every-error-in-one-run.md) | A syntax error in a function body hides only its statement, a failed import only its uses; `use src.x` from the root is checked as `use x` *(delegated)* | Accepted | 2026-11-15 |
| [1137](1137-agent-lessons-in-kit-and-mcp.md) | `ail new` AGENTS.md and the MCP `initialize` `instructions` open with the same two lessons: read the whole card once, re-read a file after `fixed ...` *(delegated)* | Accepted | 2026-11-15 |
| [1138](1138-string-slip-certain-fixes.md) | A literal `{` in a string that only text can follow, `\}`, `sep.join(xs)` and `"x" + s.pad_left(2, '0')` are certain fixes; amends 1130 *(delegated)* | Accepted | 2026-11-16 |
| [1139](1139-small-agent-slips-certain-fixes.md) | `for i, x in xs`, `n.pad_left` and `by: fn` are certain fixes; a missing project `use`, a held `T ! E`, `[[] for ..]` and `opt.map` get one clear help; amends 1130 *(delegated)* | Accepted | 2026-11-17 |
| [1140](1140-standard-text-failure.md) | The standard text failure: prelude `error struct Fail "{msg}"`, `fn f() ! Fail`, `return Fail(msg: "...")`; err.str.4 rewrites `! str` to it as a certain fix; `?` passes text on as a `Fail`; amends 1129, 1130, 1135 | Accepted | 2026-11-17 |
| [1141](1141-branch-free-selects-with-guards.md) | Small two-way branches become branch-free selects (`csel`/`csinc`, `cmov`); checked arms run unchecked only inside a range guard, else the original checked branch runs; exact halving after a parity test *(delegated)* | Accepted | 2026-11-17 |
| [1142](1142-element-wise-vector-loops-and-list-alias-classes.md) | Native: element-wise `float` loops run two iterations at a time with no overlap test (lists never share elements); an element store forgets only lists not known apart; loop headers keep what the loop can't write; repeated field and list-header loads move before the loop *(delegated)* | Accepted | 2026-11-17 |
| [1143](1143-split-loops-parallel-head.md) | A loop the judge keeps in order runs its leading bindings (the head) on the pool a block at a time and the rest in order (conc.par.20); the chunk scan takes fields, `match`, `if x :=`, `else`, tuples, literals and comprehensions (amends conc.par.8, conc.par.13) *(delegated)* | Accepted | 2026-11-17 |
| [1144](1144-four-element-vector-passes.md) | Native: element-wise `float` loops run four iterations a pass with a `Vec4` (one 256-bit register on x86-64, two 128-bit on ARM64, split before allocation), after single iterations up to a 32-byte boundary; then two, then one; same bits as the scalar loop *(delegated)* | Accepted | 2026-11-18 |
| [1145](1145-int-lanes-with-an-overflow-mask.md) | Native: element-wise `int` loops (`+ - & \| ^`) run in lanes; each pass tests an overflow mask before it stores, and a pass that overflows writes nothing and hands over to the scalar loop, which traps as before; a vector may be read in a block its definition dominates; splats are made once before the loop *(delegated)* | Accepted | 2026-11-18 |
| [1146](1146-optional-results-in-the-callers-frame.md) | Native: a present optional of a number that its caller only tests and unwraps is stored in a cell of the caller's frame, through a second entry `NAME$out`, not in a heap box (native.stack.3); a second result register is rejected | Accepted | 2026-11-18 |
| [1147](1147-calc-miss-fixes.md) | Certain fixes after the calculator rerun: `mut` on a stored-into parameter when nothing reads it after, `pass` deleted never `todo`, two err.str.4 gaps, no err.prop.1 under err.str.2, a core card line on `% -1` and `checked_rem`. |
| [1148](1148-map-lookups-compiled-into-the-caller.md) | Native: a `Map` or `Set` lookup that hits at once makes no call (hash and two index slots for word keys, the key cache for `str` keys, compiled into the caller); `m[k] op= v` and `m[k] = v` after `m.get(k) else` store through the entry the lookup found (native.map.1); a table's slot is the top bits of its hash, so integer keys in a row never collide *(delegated)* | Accepted | 2026-11-18 |
| [1149](1149-structs-kept-in-place-in-lists.md) | Native: a `List[S]` keeps `S` in place when its one to eight fields are `int`, `float`, `bool` or `char`; `xs[i]` is the address of the fields in the list's block; the layout is chosen per struct for the whole program, and any use that needs objects boxes it (native.flat.1) *(delegated)* | Accepted | 2026-11-18 |
| [1150](1150-select-chains-index-selects-unsigned-division.md) | Native: an `if`/`elif` chain becomes selects level by level; a picked index keeps its branch only when the pick feeds itself round a loop (amends native.select.1); `x / c`, `x % c` of a never-negative `x` use the unsigned high multiply (extends native.range.3); grow calls out of line, list literals without capacity tests *(delegated)* | Accepted | 2026-11-18 |
| [1151](1151-conditional-stores-as-selects.md) | Native: a branch whose arms store integers to slots of an object its block already stores to becomes selects and stores that always run; a checked `+` or `-` runs unchecked behind a sign-bit overflow test, else the original checked branch (native.select.3) *(delegated)* | Accepted | 2026-11-18 |
| [1152](1152-optionals-across-edges-as-two-values.md) | Native: an optional of a number carried from block to block (`mut best := none` in a loop) is two SSA values, present and number, with no box (native.stack.4); a cell per variable is rejected | Accepted | 2026-11-18 |
| [1154](1154-arm64-multiply-add.md) | arm64: an unchecked `mul` read only by the unchecked `add` or `sub` after it in its block is one `madd` or `msub`; x86-64 has no such instruction and is unchanged *(delegated)* | Accepted | 2026-11-18 |
| [1155](1155-builder-loop-pool-threshold.md) | Native: a loop the compiler chose that builds a list by `push` runs in order below 256 operations an iteration when the elements are not numbers (16 for numbers, as before); measured (amends conc.par.14, ADR 0938) *(delegated)* | Accepted | 2026-11-18 |
| [1156](1156-structs-with-pointers-kept-in-place.md) | Native: a struct kept in place in a list may hold texts, lists and other pointers; its block has kind 32 + fields and the collector scans `len` elements of it; copies are those of a struct object (native.flat.2) *(delegated)* | Accepted | 2026-11-18 |
| [1157](1157-counted-loops-need-more-work-for-the-pool.md) | Native: a loop the compiler chose whose work is all counted (no loop, recursion, unpriced call or allocation in its body) needs 1048576 operations for the pool, 16777216 when its body is one element-wise store of floats; a `/` or `%` counts 16, or 4 and 6 by an integer literal (amends conc.par.14) *(delegated)* | Accepted | 2026-11-18 |
| [1158](1158-heap-page-of-265-cache-lines.md) | Native heap: a page is 265 cache lines (16,960 bytes), so blocks in neighbouring pages are 576 bytes apart in the low 12 address bits and a loop that reads one list and writes the next does not alias at 4 KB (amends ADR 0562); a page starts 8 bytes before a line, so a large list's elements start one *(delegated)* | Accepted | 2026-11-18 |
| [1159](1159-string-sort-keyed-pairs.md) | Runtime: `sort()` of 64 or more strings merges (first eight bytes as a big-endian key, string) pairs; equal keys compare the strings; same order, still stable *(delegated)* | Accepted | 2026-11-18 |
| [1160](1160-struct-list-loops-checks-constants-addresses.md) | Native: the check of an element kept in place leaves a counted loop (native.bce.18); `float` constants of a call-free loop are held in registers (completes ADR 1154's open item); arm64 `add` with a shifted operand for `a + x * 2^k`, x86-64 shift for `x * 2^k` *(delegated)* | Accepted | 2026-11-18 |
| [1161](1161-in-place-report-and-field-cap.md) | Tools and native: `ail perf --explain` prints, for each struct the program has a list of, whether lists keep it in place and the first reason when not; a struct of up to 16 fields is kept in place (was eight), measured (amends tool.perf.1, native.flat.1) *(delegated)* | Accepted | 2026-11-18 |
| [1162](1162-conditional-sums-as-checked-selects.md) | Native: `if c: n += w` (one checked `add` or `sub` on one arm) is `n + select(c, w, 0)` with the sum still checked: no guard and no slow path; `w` of 1 is the condition as 0 or 1; `AIL_OPT_OFF=selsum` (native.select.4) *(delegated)* | Accepted | 2026-11-18 |
| [1163](1163-error-type-shape-fixes.md) | Certain fix for `str ! str` (err.str.2) when the body shows which returns fail; err.msg.3 declares the text field an `error struct` message shows; card wording. |
| [1164](1164-guessed-std-names-fixes.md) | Diagnostics: `some(x)` is rewritten to `x`, `str.index_of`/`position` to `find`, a blank argument to `trim_start` is dropped (certain); `a.min()` and `a if c else b` get help *(delegated)* | Accepted | 2026-11-18 |
| [1165](1165-sweep-skips-unreached-pages.md) | Runtime: the collector's marker sets one byte per page a pointer reached; the sweep gives small pages with no such byte back to the page pool without reading them *(delegated)* | Accepted | 2026-11-18 |
| [1166](1166-held-result-one-step-fix.md) | Diagnostics: `r := f(x)` then `if t := r` gets a certain fix writing `if t := f(x)` (err.use.1; amends ADR 1130) *(delegated)* | Accepted | 2026-11-18 |
| [1167](1167-else-text-and-discarded-value-fixes.md) | Certain fixes: `else "text"` in a function that fails with text, `_ :=` on a `T?` statement, and a fallback line for a discarded value with a block. |
| [1168](1168-open-collection-later-use-fix.md) | Certain fix: a `[]` or `{}` whose first use only reads it gets `List[T]()`, `Set[T]()` or `Map[K, V]()` from a later `push`, `add` or `m.get(k) else d` (type.coll.13) *(delegated)* | Accepted | 2026-11-19 |
| [1169](1169-final-run-first-draft-misses.md) | Fixes and help for the final run's first-draft misses: pad fix for any receiver, pad-name help, `BigInt.to_int`, `to_list` on a list, optional if branches *(delegated)* | Accepted | 2026-11-19 |
| [1170](1170-float-parse-marker-and-split-marks.md) | Runtime: `s.to_float() else` gets the number or one marker NaN no text parses to, with no boxed optional and no flag; a one-byte `split` reads every separator from a word of marks *(delegated)* | Accepted | 2026-11-20 |
| [1171](1171-language-version-0-2.md) | The language version becomes 0.2: `ail new` writes `ail 0.2`, `ail 0.1` trees stay accepted, `fix --migrate` rewrites the line *(delegated)* | Accepted | 2026-11-20 |
| [1172](1172-first-draft-build-fixes.md) | Certain fixes that make a failed first draft build: helper on a built-in type as a function and its calls, `abs_val`, `xs.get(i)`, `c.to_int() - 48`, list of one, `(a, b) :=`, `xs[a else d]` *(delegated)* | Accepted | 2026-11-20 |
| [1173](1173-optional-typing-first-draft-fixes.md) | A `none` local compared with `none` keeps waiting for its type; `T?` method and `?` help quote the line; err.else.3 fix withheld when the name is used; `\"` in an interpolation and `io.print` get right fixes *(delegated)* | Accepted | 2026-11-21 |
| [1174](1174-public-corpus-layout.md) | The public corpus: `corpus/sets/SET/NAME/` beside the first 300, one licence line, the mistakes pairs with `why.tsv`, `tools/corpus/corpus.py` and the gate suite `corpus_sets` *(delegated)* | Accepted | 2026-11-21 |
| [1175](1175-more-first-draft-certain-fixes.md) | More certain fixes for first drafts: empty `{}` that nothing can fill, `+` on text in comprehensions, closures and interpolations, `unreachable` with no message, `return a, b`, `(a..b).rev()`, `xs.count(v)` *(delegated)* | Accepted | 2026-11-25 |
| [1176](1176-cards-teach-the-form-to-write.md) | The cards give the form to write next to each rewritten spelling, add the forms with no fix (a `mut` parameter and its call, a method on a `T?`, counting down, joining lists, `unreachable("why")`) and state edge behaviour from the spec; the core card is chosen by measured cause *(delegated)* | Accepted | 2026-11-25 |
| [1177](1177-one-call-lookup-and-forgiving-ask.md) | One call answers a lookup: `ail ask NAME...` prints each function's rule sentences and example lines, other languages' names answered from the checker's table, questions in any common form, `tests` and `where`, an unknown command names the one meant *(delegated)* | Accepted | 2026-11-25 |
| [1178](1178-list-get-and-concat.md) | `xs.get(i)` gives a `T?` (`none` outside the list) and `xs.concat(ys)` a new list, `s.find(sub, from)` searches from a position, `b.pow(e)` is an `int` power; `xs + ys` on lists gets the certain fix to `concat`; `at`, `nth` and `remove` on a list get help *(delegated)* | Accepted | 2026-11-25 |
| [1179](1179-checker-rough-edges-optional-branches.md) | Checker rough edges: `T` and `T?` branches give `T?` (type.opt.11), `_` repeats in nested scopes, certain fixes for `for c in s`, omitted optional fields, `char - char`, `int` beside a sized integer, `extend` on a new `[]` *(delegated)* | Accepted | 2026-11-25 |
| [1180](1180-literal-parameters-may-hide-a-local.md) | A function literal's parameters and a comprehension's variables may hide a local (expr.bind.16); statements keep no shadowing | Accepted | 2026-11-26 |
| [1181](1181-optional-try-fails-with-text.md) | `?` on an optional fails with text in a `T ! str` or `Fail` function: the context, else `a value is absent` (err.prop.6) | Accepted | 2026-11-26 |
| [1182](1182-tested-optional-reads-as-its-value.md) | A tested optional reads as its value (type.opt.12): an immutable `T?` local after `!= none`, in operators, receivers, arguments and returns; elsewhere still `T?` | Accepted | 2026-11-26 |
| [1183](1183-json-text-form-and-task-results.md) | A `Json` value's text is JSON (`j.to_str()`, `print(j)`, `"{j}"`), no longer the variant dump; a task handle pushed to a list gets help that writes `[f(x) par for x in xs]` *(delegated)* | Accepted | 2026-11-26 |
| [1184](1184-ail-eval.md) | `ail eval PART...` prints the value and type of expressions with no file: the parts run in one scratch `main`, a binding or `use` part sets up, a failing part names itself *(delegated)* | Accepted | 2026-11-26 |
| [1185](1185-bare-commands-mean-the-package-here.md) | A bare `ail check`, `run`, `test` or `build` acts on the package in the current directory; `ail test DIR` and `ail build DIR` work; `assert a == b` gets a certain fix to `assert(a == b)`; `Num(int)` says the field needs a name *(delegated)* | Accepted | 2026-11-26 |
| [1186](1186-ail-perf-run-counts.md) | `ail perf FILE [ARGS...]` runs the program with a counter at each statement and prints the functions and lines that ran the most (counts, not time); instrument mode `counts` |
| [1187](1187-heap-goal-and-page-return.md) | Runtime: the collection trigger is a goal that adapts (twice the live data, wider only while collecting takes over 6% of run time), and free pages the next cycle does not need go back to the system *(delegated)* | Accepted | 2026-11-26 |
| [1188](1188-channels-wake-one-sleeper.md) | Runtime: a channel change wakes one sleeping task (two lines of sleepers, each on its own word), the wake-up call is made after the lock is released, a thread looks briefly before it sleeps; the task queue stays one queue, by measurement *(delegated)* | Accepted | 2026-11-26 |
| [1189](1189-edit-oracle.md) | The edit oracle: a plain `ail test` on a file that differs from `HEAD` runs the changed pure functions of both versions on generated inputs and prints `changed behaviour:` and `same behaviour:` lines; `--against OLD`, `--no-oracle` | Accepted | 2026-11-26 |
| [1190](1190-affected-tests-inside-check.md) | `ail check` with no error runs the tests that have no stored pass and prints `tests: R run, P pass (C cached)`; a pass is keyed by the text of every declaration the test reaches by name; a failing test is exit 1; `--no-tests`, `AIL_CHECK_TESTS=0` *(delegated)* | Accepted | 2026-11-26 |
| [1191](1191-start-up-image-for-constants.md) | `ail build` computes constants at build time and keeps the objects in a start-up image in the executable's data (macOS host builds; lists, text, structs, enums, optionals, tuples); tables and `ref`s are computed at start-up as before *(delegated)* | Accepted | 2026-11-26 |
| [1194](1194-tool-reports-cross-checked-by-a-fuzz-gate.md) | Tool reports are cross-checked by a fuzz gate: generated programs with a known graph and a random edit, `ask`, the impact, `test --affected`, `verify`, `diff` and the fixes against the model and real runs (fuzz.tool.1-6, suite `toolfuzz`) *(delegated)* | Accepted | 2026-11-26 |
| [1195](1195-new-projects-deny-by-default.md) | `ail new` projects run deny-by-default: `package NAME caps fs=.,env,clock,random`; manifest path scopes are taken from the manifest's directory, and a refused call names the `caps` entry to add | Accepted | 2026-11-26 |
| [1196](1196-ail-mv.md) | `ail mv NAME... MODULE` moves declarations into a module in one step (the `move` edit takes `"ids"`), makes the module's first file, and makes a moved struct's fields `pub` when it is used outside |
| [1197](1197-bytes-loops-in-place-and-joined-map-keys.md) | `for b in bs` over a `bytes` reads the bytes in place, and `m[xs.join("")]` for a `List[char]` asks the map before it makes the string (amends native.map.1) *(delegated)* | Accepted | 2026-11-26 |
| [1198](1198-none-local-typed-by-its-other-operand.md) | A `none` local used as an operand before its first assignment takes its type from the other operand (type.opt.9), so `mut best := none` then `best == none or v > best` compiles *(delegated)* | Accepted | 2026-11-26 |
| [1199](1199-public-error-set-fix.md) | err.type.3 names the errors a public function was inferred to fail with and offers the fix that writes them (a guess, not a certain fix); the float-pattern help (expr.match.7) points to a guard; `check --fix` writes certain fixes behind a syntax error; `+` on text after the `else` of a one-line `if` | Accepted | 2026-11-26 |
| [1200](1200-first-draft-retries-round-two.md) | `run`, `build` and `test` show the `expr.match.3` warnings as one note line (`ail check` keeps the full text); a worker-pool how-to; `+` on text help for parts that hold quotes *(delegated)* | Accepted | 2026-11-26 |
| [1201](1201-enumerate-loops-without-pairs.md) | `for i, x in xs.enumerate()` over a list walks the list with a hidden count, no list of pairs; a `List[char]` join bound by the statement before a map lookup is looked up from the characters too (widens the native.map.1 sentence of ADR 1197) *(delegated)* | Accepted | 2026-11-26 |
| [1202](1202-first-draft-foreign-habit-fixes.md) | Fixes for `xs[i], xs[j] = xs[j], xs[i]` (`xs.swap(i, j)`), `[...xs, x]` (`xs.concat`), two keyword names in one declaration (both reported), and `+` after a fallback `else` *(delegated)* | Accepted | 2026-11-26 |
| [1203](1203-certain-first-draft-fixes.md) | The error set of a public function, `?` on an unhandled failure the function can pass on (or in `main`), and a float literal in a pattern as a guard are certain fixes *(designer)* | Accepted | 2026-11-26 |
| [1204](1204-task-group-results.md) | `TaskGroup[T]()` holds tasks that return `T`; `g.wait_all()?` returns their results as a `List[T]` in the order added (extends conc.task.8) *(delegated)* | Accepted | 2026-11-26 |
| [1205](1205-audit-agent-gaps.md) | Audit gaps: `fs=@tmp` for new projects (eff.allow.13), a warning for `e else a OP b` (expr.prec.1), `ail card full` named first in the kit and docs, `push(spawn ...)` help names `TaskGroup[T]` *(delegated)* | Accepted | 2026-11-26 |
| [1206](1206-more-certain-fixes-from-the-mistakes-corpus.md) | Certain fixes for `a, b = e1, e2` (through a temporary), a module's error type in the `main` signature fix, and `.unwrap()` on a call *(delegated)* | Accepted | 2026-11-26 |
| [1207](1207-std-db.md) | `std.db`: an embedded SQL database written in AIL; strict column types, `?` parameters, typed rows, transactions, a crash-safe log file *(delegated)* | Accepted | 2026-11-26 |
| [1208](1208-checkout-ail-is-stage-2.md) | In a checkout `./ail` runs stage 2 (stage 1, built by the seed, rebuilds the tree); `AIL_USE_SEED=1` keeps stage 1; amends ADR 0855 *(delegated)* | Accepted | 2026-11-26 |
| [1209](1209-fallible-task-groups.md) | `TaskGroup[T ! E]()` holds tasks that can fail; `wait_all()` fails with the first failure in add order and cancels the tasks after it; a `unique` struct may hold a `TaskGroup[T]` (amends conc.task.8, conc.task.10) *(delegated)* | Accepted | 2026-11-26 |
| [1210](1210-seed-mirror-voltare.md) | Seeds mirrored on seeds.voltare.us (immutable tags, manifest); fetch tries the mirror, then the GitHub release; pinned hashes stay the trust root | Accepted | 2026-11-26 |
| [1211](1211-keyword-names-and-silent-surprises.md) | A keyword used as a name is renamed by a certain fix inside a function; `s.to_int()` where an `int` is wanted gets help and an `else 0` fix; `x ^ 2` warns *(delegated)* | Accepted | 2026-11-26 |
| [1212](1212-std-xml.md) | `std.xml`: `parse` to a `Node` tree, slash-path `find`/`find_all`, `write`, `escape`; DOCTYPE refused so no entity expansion *(delegated)* | Accepted | 2026-11-26 |
| [1213](1213-proc-run-options.md) | `proc.options()` and `run_with`, `run_bytes_with`, `start_with` (working directory, environment, input, time limit); `proc.pid`, `os.hostname` *(delegated)* | Accepted | 2026-11-26 |
| [1214](1214-std-url.md) | `std.url`, written in AIL: RFC 3986 `parse` into a `Url`, `to_str`, `resolve`, `join_path`, percent and form codecs, query pairs; used as `url` *(delegated)* | Accepted | 2026-11-26 |
| [1215](1215-bytes-binary-reads-and-pushes.md) | Fixed-width integer and float reads on `bytes` (`u32_le(at)` and kin, `uvarint`) and binary pushes onto a `List[u8]` *(delegated)* | Accepted | 2026-11-26 |
| [1216](1216-path-completion.md) | `std.path` gains `is_abs`, `clean`, `abs`, `parts`, `join_all`, `rel`, `with_ext`, `split_ext`, `match` (glob with `[a-z]` classes) and `expand_home` (std.path.6–14) *(delegated)* | Accepted | 2026-11-26 |
| [1217](1217-http-router.md) | `std.net.http` router: `http.router()` with `:name` and `*name` patterns, 404 and 405 with `allow`, static mounts, a hook; `http.Req` with `param`, `json`, `form`; response helpers `text`, `html`, `json`, `redirect`, `not_found`, `mime_type` *(delegated)* | Accepted | 2026-11-26 |
| [1218](1218-std-textdiff.md) | `std.textdiff` in AIL: Myers shortest line diff (`lines`), `diff -u` text (`unified`), strict `apply` with a `PatchError`, `stat`, Levenshtein `distance` and `similarity` *(delegated)* | Accepted | 2026-11-26 |
| [1219](1219-std-semver.md) | `std.semver`: SemVer 2.0.0 `Version` (parse, `compare`, `Ord`, `bump`) and npm-style ranges (`parse_range`, `satisfies`, `max_satisfying`), written in AIL *(delegated)* | Accepted | 2026-11-26 |
| [1220](1220-std-ini.md) | `std.ini`: `ini.parse` reads INI into `Json` (all values `Str`), `ini.write`, `ini.parse_env` reads `.env` into a `Map` with `${VAR}` from the file; a duplicate is an error *(delegated)* | Accepted | 2026-11-26 |
| [1221](1221-monotonic-clock-and-durations.md) | `time.mono_ns()` and `time.since_ms(start_ns)` (monotonic on Linux, macOS and Windows; the runtime's deadline clock too), `date.duration_text(ms)` and `date.parse_duration(text)`; `test.clock` covers `mono_ns` *(delegated)* | Accepted | 2026-11-26 |
| [1222](1222-std-net-websocket.md) | `std.net.websocket`: a WebSocket client and server (RFC 6455) in AIL over `Conn`; `recv` joins fragments, answers ping and close, enforces the RFC rules (std.net.33-41) *(delegated)* | Accepted | 2026-11-26 |
| [1223](1223-std-textwrap.md) | `std.textwrap`: display width, wrap, dedent, indent, aligned tables, natural sort key, written in AIL *(delegated)* | Accepted | 2026-11-26 |
| [1224](1224-std-stats.md) | `std.stats`: mean, median, mode, variance, stdev, percentile, quantiles, histogram, correlation, moving average on a `List[float]`; `none` for empty input *(delegated)* | Accepted | 2026-11-26 |
| [1225](1225-channels-look-longer-before-sleeping.md) | Runtime: a thread looks at a channel 50,000 times (was 8,000) before it sleeps; a pool of one worker goes from 0.92 s to 0.72 s *(delegated)* | Accepted | 2026-11-26 |
| [1297](1297-std-validate.md) | `std.validate`, written in AIL: email with IDNA domains, Punycode, E.164 phone, IP and CIDR, host names, Luhn and card numbers; used as `validate` *(delegated)* | Accepted | 2026-11-27 |
| [1226](1226-compiler-wider-heap-goal.md) | The toolchain's own compiler (`compiler/main.ail`) may widen its heap goal to five times the live bytes; programs keep ADR 1187's three *(delegated)* | Accepted, amended by [1697](1697-large-builds-hold-twice-live.md) | 2026-11-26 |
| [1237](1237-tls-server.md) | A TLS 1.3 server: `net.serve_tls`, `net.listen_tls`, `listen_tls_alpn`, `Conn.alpn`, `http.serve_tls`, `Router.serve_tls`; ECDSA P-256 and RSA-PSS keys from PEM files, HelloRetryRequest, unaudited signing (std.net.46-49) *(delegated)* | Accepted | 2026-11-27 |
| [1227](1227-int-and-float-math-helpers.md) | `int` `gcd`, `lcm`, `isqrt`, `is_pow2`, `log2`; `float` `log2`, `is_nan`, `is_finite`, `is_infinite` and `float.PI`, `E`, `TAU`, `INF`, `NAN` *(delegated)* | Accepted | 2026-11-27 |
| [1228](1228-std-log-fields.md) | `std.log`: `key=value` fields, JSON lines and a file target, opt-in; amends 0628 *(delegated)* | Accepted | 2026-11-27 |
| [1229](1229-test-golden-and-temp-fixtures.md) | `std.test` golden files (`AIL_UPDATE_GOLDEN=1`) and temporary fixture directories *(delegated)* | Accepted | 2026-11-27 |
| [1230](1230-http-gzip-responses.md) | `std.net.http`: `r.gzip()` answers text bodies with gzip when the client accepts it *(delegated)* | Accepted | 2026-11-27 |
| [1231](1231-args-subcommands-env-version.md) | `std.args`: subcommands, environment fallbacks (`Spec.from_env`) and `--version` *(delegated)* | Accepted | 2026-11-27 |
| [1232](1232-json-pointer-and-merge-patch.md) | `Json.pointer` (RFC 6901) and `Json.merge` (RFC 7386) as prelude methods *(delegated)* | Accepted | 2026-11-27 |
| [1233](1233-http-client-helpers-and-retry.md) | `std.net.http` client helpers: `get_json`, `post_json`, `post_form`, multipart, `retry` with jittered backoff *(delegated)* | Accepted | 2026-11-27 |
| [1234](1234-std-lru.md) | `std.lru`: `Cache` (least recently used eviction) and `Ttl` (entries also expire) on one `Map` and index-linked arrays, written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1235](1235-std-throttle.md) | `std.throttle`: token bucket, sliding-window limiter and `pace` over channels, written in AIL on `time.mono_ns` *(delegated)* | Accepted | 2026-11-27 |
| [1240](1240-std-compress-unzstd.md) | `compress.unzstd`: an in-house Zstandard (RFC 8878) decoder; every frame, skippable frames, content size and XXH64 checksum checked; dictionaries `unsupported` (std.compress.14) *(delegated)* | Accepted | 2026-11-27 |
| [1241](1241-brotli-decompression.md) | `compress.unbrotli`: an in-house Brotli decoder (RFC 7932) in the native runtime, static dictionary generated from the RFC data and inflated once per process (std.compress.12-13) *(delegated)* | Accepted | 2026-11-27 |
| [1242](1242-std-uuid-base32-base58.md) | `std.uuid` (v4, v7, parse, order), `std.base32` (RFC 4648, extended hex, Crockford) and `std.base58` (Bitcoin), written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1243](1243-std-template.md) | `std.template`: `{{name}}` text templates over `Json` with `#each`, `#if` and HTML escaping on by default *(delegated)* | Accepted | 2026-11-27 |
| [1244](1244-std-hash-raw-digests.md) | `std.hash`: `_bytes` forms that return the raw digest as `bytes` *(delegated)* | Accepted | 2026-11-27 |
| [1245](1245-std-decimal.md) | `std.decimal`: exact base-10 `Decimal` on `std.bigint` (`+ - *`, comparison by value, `divide` and `round` with an explicit scale and one of seven rounding modes), written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1246](1246-std-bitset-bloom.md) | `std.bitset` (dense set of 0 to n - 1 in 64-bit words) and `std.bloom` (Bloom filter on it), written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1247](1247-date-patterns-and-rfc-text.md) | `std.time.date`: `format`/`parse` with patterns, RFC 3339 and RFC 2822 text *(delegated)* | Accepted | 2026-11-27 |
| [1248](1248-std-cbor-msgpack.md) | `std.cbor` and `std.msgpack`: `encode(j Json) bytes` and `decode(data bytes) Json` for CBOR and MessagePack; byte strings read as base64 `Str`, non-text keys and `ext` are refused *(delegated)* | Accepted | 2026-11-27 |
| [1249](1249-std-cron.md) | `std.cron` in AIL: `cron.parse` (five or six fields, names, steps, `@daily` macros), `next`, `prev`, `upcoming`, `matches` and `in_zone` for time zones, with skipped and repeated wall times defined *(delegated)* | Accepted | 2026-11-27 |
| [1250](1250-std-image-png.md) | `std.image` (RGBA8 `Image`) and `std.image.png`: PNG decode (all color types, depths, tRNS, Adam7) and encode, written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1251](1251-std-tar.md) | `std.tar`: `read`/`write` of a `List[Entry]` (ustar, pax, GNU long names, gzip by magic), `list`, `extract` that refuses unsafe paths and links before writing, `create`, written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1252](1252-fs-watch.md) | `fs.watch`: changes under a directory as a channel of events *(delegated)* | Accepted | 2026-11-27 |
| [1253](1253-std-net-sse.md) | `std.net.sse`: Server-Sent Events server streams and a reconnecting client *(delegated)* | Accepted | 2026-11-27 |
| [1254](1254-std-term-progress-and-prompts.md) | `std.term`: styled text, progress bars, spinners and prompts *(delegated)* | Accepted | 2026-11-27 |
| [1255](1255-std-jwt.md) | `std.jwt`: JSON Web Tokens, HMAC signing and claim checks (unaudited) *(delegated)* | Accepted | 2026-11-27 |
| [1256](1256-std-unicode.md) | `std.unicode`: normalization, case folding, mark stripping, grapheme clusters *(delegated)* | Accepted | 2026-11-27 |
| [1257](1257-std-config-writers.md) | `toml.write` and `yaml.write`, and `inf`/`nan` in the TOML and YAML readers *(delegated)* | Accepted | 2026-11-27 |
| [1258](1258-std-markdown.md) | `std.markdown`: CommonMark and GFM tables to a tree and to escaped HTML *(delegated)* | Accepted | 2026-11-27 |
| [1259](1259-std-csv-writer.md) | `std.csv`: dialects, streaming, and struct rows by derive *(delegated)* | Accepted | 2026-11-27 |
| [1260](1260-std-ordcoll.md) | `std.ordcoll`: ordered map, ordered set and indexed priority queue *(delegated)* | Accepted | 2026-11-27 |
| [1261](1261-std-imageops.md) | `std.image.ops`: resize, crop, rotate, flip, grayscale, compositing and drawing *(delegated)* | Accepted | 2026-11-27 |
| [1262](1262-std-net-smtp.md) | `std.net.smtp`: an SMTP client and MIME builder *(delegated)* | Accepted | 2026-11-27 |
| [1263](1263-regex-literal-prefix-scan.md) | std.regex scans for a literal prefix before the DFA and the Pike VM *(delegated)* | Accepted | 2026-11-27 |
| [1264](1264-std-humanize.md) | `std.humanize`: locale-aware numbers, percentages, compact numbers, byte sizes, ordinals and relative times, written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1265](1265-std-kv-scan-batch.md) | `std.kv`: sorted scans and all-or-nothing batches *(delegated)* | Accepted | 2026-11-27 |
| [1266](1266-semver-resolve.md) | `semver.resolve`: a dependency resolver in `std.semver` *(delegated)* | Accepted | 2026-11-27 |
| [1267](1267-std-oauth2.md) | `std.oauth2`: an OAuth 2.0 client written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1268](1268-std-textdiff-words-patience.md) | `std.textdiff` gains a word diff and a patience line diff *(delegated)* | Accepted | 2026-11-27 |
| [1269](1269-std-net-web.md) | `std.net.web`: cookies, sessions, CSRF, CORS and uploads for the HTTP server *(delegated)* | Accepted | 2026-11-27 |
| [1270](1270-std-resilience.md) | `std.resilience`: retry with backoff and jitter, circuit breaker, deadlines *(delegated)* | Accepted | 2026-11-27 |
| [1271](1271-std-postgres.md) | `std.db.postgres`: a PostgreSQL client in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1272](1272-std-html.md) | `std.html`, written in AIL: browser-rule `parse` and `parse_fragment` that never fail, CSS selector `select`, readable `to_text`, `write`, `escape`/`unescape`, allowlist `sanitize` *(delegated)* | Accepted | 2026-11-27 |
| [1273](1273-std-i18n.md) | `std.i18n`: message catalogs *(delegated)* | Accepted | 2026-11-27 |
| [1274](1274-zstd-brotli-writers.md) | `compress.zstd` and `compress.brotli` write valid frames without a match search *(delegated)* | Accepted | 2026-11-27 |
| [1275](1275-std-cloud-s3.md) | `std.cloud.s3`: an S3-compatible object storage client with SigV4 *(delegated)* | Accepted | 2026-11-27 |
| [1276](1276-std-net-http-middleware.md) | `std.net.http` router middleware, groups and built-ins *(delegated)* | Accepted | 2026-11-27 |
| [1277](1277-std-graphql.md) | `std.graphql`: `graphql.parse` reads query documents into a tree, `write` prints it, a `Client` posts a query as JSON over `std.net` and decodes `data` and `errors`; replies with errors are replies *(delegated)* | Accepted | 2026-11-27 |
| [1278](1278-std-qr.md) | `std.qr`: QR Code Model 2 encoder (modes, versions 1-40, levels, masks) with matrix, text art and SVG output, written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1279](1279-std-barcode.md) | `std.barcode`: Code 128, Code 39, EAN-13, UPC-A and Interleaved 2 of 5 as bar-width lists, check digits, decoding from widths, text art and SVG, written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1280](1280-router-hijack-websocket-upgrade.md) | A router route can take over its connection: `Exchange.hijack`, `Router.upgrade`, `websocket.upgrade` *(delegated)* | Accepted | 2026-11-27 |
| [1281](1281-std-jobs.md) | `std.jobs`: an in-process job queue and scheduler *(delegated)* | Accepted | 2026-11-27 |
| [1282](1282-std-feed.md) | `std.feed`: RSS 2.0, RSS 1.0, Atom and JSON Feed read into one `Feed`/`Item` model, date parsing, enclosures; RSS 2.0, Atom and JSON Feed written *(delegated)* | Accepted | 2026-11-27 |
| [1283](1283-std-mysql.md) | `std.db.mysql`: a MySQL and MariaDB client in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1284](1284-std-db-tls.md) | TLS for `std.db.postgres` and `std.db.mysql` *(delegated)* | Accepted | 2026-11-27 |
| [1285](1285-std-net-http2-server.md) | `std.net.http2`: an HTTP/2 server *(delegated)* | Accepted | 2026-11-27 |
| [1286](1286-std-net-grpc.md) | `std.net.grpc`: gRPC over HTTP/2 *(delegated)* | Accepted | 2026-11-27 |
| [1287](1287-std-net-static-files.md) | `std.net.fileserve`: validators, ranges and precompressed files for static serving *(delegated)* | Accepted | 2026-11-27 |
| [1288](1288-std-db-redis.md) | `std.db.redis`: a Redis client in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1289](1289-std-image-gif-webp.md) | `std.image.gif` (GIF decode to whole-canvas RGBA8 frames with delays and loop count) and `std.image.webp` (lossless VP8L decode), written in AIL *(delegated)* | Accepted | 2026-11-27 |
| [1298](1298-std-webp-lossy-alpha-animation.md) | `std.image.webp` lossy (VP8 key frames), alpha (`ALPH`) and animation (`ANIM`/`ANMF`) decode, with `webp.decode_animation` *(delegated)* | Accepted | 2026-11-27 |
| [1290](1290-std-wasm.md) | `std.wasm`: WebAssembly binary modules, read, checked and written *(delegated)* | Accepted | 2026-11-27 |
| [1291](1291-std-net-imap.md) | `std.net.imap`: an IMAP client and MIME parser *(delegated)* | Accepted | 2026-11-27 |
| [1292](1292-deflate-flush-compressed-websocket-send.md) | `compress.deflate_flush` and compressed WebSocket sends *(delegated)* | Accepted | 2026-11-27 |
| [1293](1293-std-protobuf.md) | `std.protobuf`: proto3 wire format (`decode`, `encode`), a dynamic `Message` by field number with unknown fields kept, `.proto` schemas (`parse_schema`), typed `to_json` and `from_json` *(delegated)* | Accepted | 2026-11-27 |
| [1294](1294-std-sqlite.md) | `std.sqlite`: read SQLite 3 database files in AIL (schema, tables by scan and rowid, index entries, overflow pages); no SQL, no writes *(delegated)* | Accepted | 2026-11-27 |
| [1295](1295-std-toml-yaml-conformance.md) | `std.toml` and `std.yaml` against the official test suites *(delegated)* | Accepted | 2026-11-27 |
| [1296](1296-std-unicode-layout.md) | `std.unicode` layout: display width, line breaking and word segmentation *(delegated)* | Accepted | 2026-11-27 |
| [1236](1236-std-crypto-signing.md) | `std.crypto` signing and key agreement: Ed25519, ECDSA P-256 with RFC 6979 nonces, X25519, on unaudited in-house code; bad secrets trap, bad outside input is `false` or `none` (std.crypto.5-8) *(delegated)* | Accepted | 2026-11-27 |
| [1238](1238-std-crypto-seal-open.md) | `std.crypto` authenticated encryption: `seal`/`open` (ChaCha20-Poly1305) and `seal_aes_gcm`/`open_aes_gcm` (AES-256-GCM), random nonce prepended, `bytes?` on any mismatch; labelled unaudited | Accepted | 2026-11-27 |
| [1239](1239-udp-sockets-and-name-lookup.md) | `std.net` UDP: `net.udp(addr)`, `u.send_to(addr, data)`, `u.recv(timeout_ms)` giving `Datagram? { data, from }`; `net.lookup(host)` gives every IPv4 address *(delegated)* | Accepted | 2026-11-27 |
| [1299](1299-std-png-apng.md) | `std.image.png` APNG: `png.decode_animation` (whole-canvas frames, dispose and blend ops), `png.encode_animation` and `png.is_animated` *(delegated)* | Accepted | 2026-11-27 |
| [1300](1300-std-xml-xpath.md) | `std.xml`: XPath 1.0 queries (`xpath`, `select`, `xpath_ns`), namespace-aware names and a pull `Reader` with `read_element`/`skip`; amends std.xml.14 and .16 *(delegated)* | Accepted | 2026-11-27 |
| [1301](1301-std-image-jpeg.md) | `std.image.jpeg`: baseline and progressive JPEG decode in AIL, equal to libjpeg-turbo's output, EXIF orientation *(delegated)* | Accepted | 2026-11-27 |
| [1302](1302-json-nesting-limit.md) | `parse_json` limits nesting to 512 levels; `parse_json_with` changes it *(delegated)* | Accepted | 2026-11-27 |
| [1303](1303-real-zstd-brotli-compression.md) | `compress.zstd` and `compress.brotli` compress with LZ77, Huffman and FSE at levels 1-9; amends ADR 1274 *(delegated)* | Accepted | 2026-11-27 |
| [1304](1304-enumerate-loop-fix-not-certain.md) | The `.enumerate()` loop fix of `type.tuple.5` is not certain; `ail check` no longer applies it *(delegated)* | Accepted | 2026-11-27 |
| [1305](1305-experimental-std-modules.md) | Standard modules first released after 0.2.0 are experimental in 0.3 | Accepted | 2026-11-27 |
| [1306](1306-card-std-index-line.md) | The full language card names the newer standard modules on one index line (budget 16,000 tokens) *(delegated)* | Accepted | 2026-11-27 |
| [1307](1307-outside-test-kit-and-joined-literal-fix.md) | An outside-test kit (`tools/outside-test/`), and `"n" + "{x}"` joins in one certain fix *(delegated)* | Accepted | 2026-11-27 |
| [1308](1308-check-hides-std-warnings.md) | `ail check` hides warnings located in standard-module files (check.out.5); the map `.to_owned()` fix drops the call *(delegated)* | Accepted | 2026-11-27 |
| [1309](1309-new-std-how-tos-and-habit-help.md) | How-tos for the new std surface; help, not a fix, for `Json.Int` and `@derive` *(delegated)* | Accepted | 2026-11-27 |
| [1310](1310-quick-reference-std-table-moved.md) | The quick reference's std table moves to `docs/std-modules.md` (budget 12,518 tokens) *(delegated)* | Accepted | 2026-11-27 |
| [1311](1311-large-lists-grow-in-place.md) | Large lists grow in place; never-scanned blocks weigh less in the GC goal; small-heap widening is a trial *(delegated)* | Accepted | 2026-11-27 |
| [1312](1312-std-sqlite-write.md) | `std.sqlite`: a writer that builds and rewrites SQLite 3 files *(delegated)* | Accepted | 2026-11-27 |
| [1313](1313-network-interop-and-two-hang-fixes.md) | SMTP, SSE, S3 and OAuth 2 checked against real implementations; two runtime hangs fixed *(delegated)* | Accepted | 2026-11-27 |
| [1314](1314-explain-text-cut-380.md) | `ail explain` cuts a rule's text at 380 characters (mean entry under 400) *(delegated)* | Accepted | 2026-11-28 |
| [1315](1315-c-calls-more-than-six-integer-arguments.md) | C calls with more than six integer-like arguments; the rest go on the stack per platform ABI *(delegated)* | Accepted | 2026-11-28 |
| [1316](1316-list-dot-and-mul-add.md) | `xs.dot(ys)` on lists of floats in the fixed 16-partial-sum order (slices read in place) and `a.mul_add(b, c)` *(delegated)* | Accepted | 2026-11-28 |
| [1317](1317-par-regions-learn-their-cost.md) | Native: a parallel region that finished fast on the pool is timed once in order, then stays in order while its iterations would take under 80 us there (adds conc.par.21, amends conc.par.8 and 17) *(delegated)* | Accepted | 2026-11-28 |
| [1318](1318-bounds-checks-second-loop-carried-index.md) | Bounds checks dropped for a second loop-carried index that grows by a constant (`native.bce.19`) *(delegated)* | Accepted | 2026-11-28 |
| [1319](1319-gpu-metal-host.md) | `std.gpu`: the Metal host runtime (step 1 of GPU offload; kernels stay AIL `par` loops) *(delegated)* | Accepted | 2026-11-28 |
| [1320](1320-struct-field-list-loads-hoisted.md) | A list held in a struct field is loaded once before a loop that cannot change it (`native.bce.20`) *(delegated)* | Accepted | 2026-11-28 |
| [1321](1321-spill-choice-favours-short-loop-temporaries.md) | The register allocator keeps short temporaries in loops out of memory *(delegated)* | Accepted | 2026-11-28 |
| [1322](1322-accel-capability-offload.md) | `--accel` and the `accel` capability: offload of parallel comprehensions to the GPU | Accepted | 2026-11-28 |
| [1323](1323-small-counted-loops-unrolled.md) | Small counted loops that carry an accumulator are unrolled (`native.unroll.1`) *(delegated)* | Accepted | 2026-11-28 |
| [1324](1324-bytes-integer-dot.md) | `a.dot_i8(b)` and `a.dot_u8i8(b)` on `bytes`: exact integer dot products with AVX2 and NEON kernels (`type.bytes.19`) *(delegated)* | Accepted | 2026-11-28 |
| [1325](1325-bytes-f16-reads.md) | `bytes` reads of half-precision and bfloat16 numbers *(delegated)* | Accepted | 2026-11-28 |
| [1326](1326-bytes-packed-nibble-dot.md) | `w.dot_u4i8(x)` on `bytes`: exact dot product of packed 4-bit weights and `i8` activations, one call per block (`type.bytes.23`), experimental *(delegated)* | Accepted | 2026-11-28 |
| [1327](1327-par-region-runners-caller-runs-chunks.md) | A parallel region: runners take chunks, the caller runs chunks, one wake, workers look before they sleep (`conc.par.22`) *(delegated)* | Accepted | 2026-11-28 |
| [1328](1328-tensor-f32-matmul-register-blocked.md) | `Tensor[f32].matmul`: a register-blocked x86-64 kernel, same bits *(delegated)* | Accepted | 2026-11-28 |
| [1329](1329-vector-offsets-fma-dot-rows.md) | Vector loops at a fixed offset and with `mul_add` (`native.vec.7`), and `v.dot_rows(m, stride, n)` (`type.coll.38`) *(delegated)* | Accepted | 2026-11-28 |
| [1330](1330-vector-exp-and-vector-registers.md) | `exp` in vector lanes with the scalar bits, vectors in the callee-saved registers on x86-64, `ail perf --explain` on modules *(delegated)* | Accepted | 2026-11-28 |
| [1331](1331-f16-stores-and-map-hints.md) | Half-precision stores (`push_f16_le`), `xs.dot_f16_le(b)` and `fs.will_need` for a model runner's KV cache *(delegated)* | Accepted | 2026-11-28 |
| [1332](1332-std-lane-byte-lanes.md) | `std.lane`: fixed-width byte-lane values (ordinary std types, no syntax) so one AIL kernel covers every quantized format; plan in seven PRs *(delegated)* | Proposed | 2026-11-28 |
| [1333](1333-bytes-block-nibble-product.md) | `acts.block_i8(k)` and `out.block_u4i8(...)`: packed 4-bit weights against a block of up to 16 tokens, tokens in the lanes (`type.bytes.24`), experimental *(delegated)* | Accepted | 2026-11-28 |
| [1334](1334-scalar-lists-never-scanned.md) | Lists of `int` and `float` are never scanned and weigh an eighth in the GC goal *(delegated)* | Accepted | 2026-11-28 |
| [1335](1335-sha256-hardware-kernels.md) | `hash.sha256` on SHA-NI and the ARM64 SHA2 extension, faster scalar path *(delegated)* | Accepted | 2026-11-28 |
| [1336](1336-bytes-gguf-block-sums.md) | `w.dot_q4_0(x)`, `dot_q8_0` and `dot_q4_k` on `bytes`: exact per-block integer sums of a row of GGUF blocks, one call a row (`type.bytes.25`), experimental *(delegated)* | Accepted | 2026-11-28 |
| [1337](1337-bulk-bytes-number-runs.md) | Bulk reads and pushes of number runs on `bytes` (`f64s_le`, `push_f64s_le` and kin) *(delegated)* | Accepted | 2026-11-28 |
| [1338](1338-http2-multiplexing.md) | HTTP/2 multiplexing in the native `std.net` client: streams share one connection, pool borrow, dial gate *(delegated)* | Accepted | 2026-11-28 |
| [1339](1339-tls-session-resumption.md) | TLS 1.3 session resumption in the native client: tickets cached per origin, `psk_dhe_ke`, no 0-RTT *(delegated)* | Accepted | 2026-11-28 |
| [1340](1340-gate-fanout.md) | The gate fanned out over containers, with one build per head *(delegated)* | Accepted | 2026-11-28 |
| [1341](1341-descriptor-file-handles.md) | `std.file` Reader and Writer hold a descriptor, over new `fs.fd_open`/`fd_read`/`fd_write`/`fd_close`; partly supersedes ADR 1071 *(delegated)* | Accepted | 2026-11-29 |
| [1342](1342-tls-write-lock.md) | A TLS write lock (a record and a KeyUpdate answer never interleave between tasks) and a resend of streams a GOAWAY left unprocessed *(delegated)* | Accepted | 2026-11-29 |
| [1343](1343-fold-planes.md) | `fs.fold_planes(src, tw, k, planes)`: the digit planes of a `block_u4i8` result folded to floats in one pass (`type.bytes.29`), experimental *(delegated)* | Accepted | 2026-11-29 |
| [1344](1344-block-q-multi-token.md) | `out.block_q4_0`, `block_q8_0` and `block_q4_k`: the block sums of GGUF rows for a block of tokens (`type.bytes.30`, `type.bytes.31`), experimental *(delegated)* | Accepted | 2026-11-29 |
| [1345](1345-reader-read-into.md) | `Reader.read_into(buf, n)` and `fs.fd_read_into`: reading into a caller-owned `List[u8]` so a read loop reuses one buffer *(delegated)* | Accepted | 2026-11-29 |
| [1346](1346-rows-fold-kernels.md) | `ys.rows_u4i8`, `rows_q4_0`, `rows_q8_0` and `rows_q4_k`: the finished float of a row, scales folded in order after the block kernels (`type.bytes.32`, `type.bytes.33`), experimental *(delegated)* | Accepted | 2026-11-29 |
| [1347](1347-dot-product-one-token-kernels.md) | `sdot` and AVX-VNNI forms of the one-token and few-token block-sum kernels *(delegated)* | Accepted | 2026-11-29 |
| [1348](1348-par-region-cache-and-spin.md) | Cheaper par regions, part 2: mid-size blocks from the thread cache, no clock on the way in, a spin that outlasts the gap, P-core pool on Apple Silicon (`conc.par.22`, `conc.par.24`) *(delegated)* | Accepted | 2026-11-29 |
| [1349](1349-gpu-integer-kernels.md) | Integer kernels on Metal: `block_u4i8` as a `std.gpu` dispatch *(delegated)* | Accepted | 2026-11-29 |
| [1350](1350-k-quant-block-sums.md) | `sums_q6_k`, `sums_q5_k`, `sums_q3_k`, `sums_q2_k` and the matching `block_*`: the block sums of the remaining GGUF K formats, read in place (`type.bytes.34`, `type.bytes.35`), experimental *(delegated)* | Accepted | 2026-11-29 |
| [1351](1351-gpu-exact-decode.md) | A decode token on the GPU with the CPU's bits: software binary64 in MSL *(delegated)* | Accepted | 2026-11-29 |
| [1352](1352-gpu-quant-kernels.md) | Q4_0, Q8_0 and Q4_K kernels on Metal as `std.gpu.quant` *(delegated)* | Accepted | 2026-11-29 |
| [1353](1353-gpu-layer-check.md) | A whole layer on the GPU checked against the CPU: device packing, binary64 attention, plans replayed in the cloud *(delegated)* | Accepted | 2026-11-29 |
| [1354](1354-gpu-vulkan-spirv-linux.md) | `std.gpu` on Linux: a Vulkan host and an in-house SPIR-V emitter (`block_u4i8`) *(delegated)* | Accepted | 2026-11-29 |
| [1355](1355-none-local-typed-by-its-else-fallback.md) | A `none` local read as `x else d` before its first assignment takes its type from a literal or typed-local fallback (type.opt.9); `c = c else 5` no longer traps the checker *(delegated)* | Accepted | 2026-11-29 |
| [1356](1356-first-draft-forms-and-module-habits.md) | Certain fixes for a statement on a block header's line, `a, b := x, y`, `{x:.2f}`, `mod::name`, `from m import X`, `use m.Item`, a repeated `use` and another module's private type named bare; `examples/inventory/`, a program of three modules *(delegated)* | Accepted | 2026-11-29 |
| [1357](1357-std-names-from-other-libraries.md) | Other libraries' names for standard functions (`fs.mkdir`, `json.loads`, `yaml.load`) are renamed by a certain fix or get help naming the AIL form; `mod.use.2` help lists a standard module's `pub` items only; `Json.pretty(indent)` (`json.print.4`); `Logger.debug_kv`, `warn_kv` *(delegated)* | Accepted | 2026-11-29 |
| [1359](1359-mid-size-blocks-in-spans.md) | Native heap: blocks of 8 to 14 KB come from three mid-size classes packed in spans of 5, 3 and 7 pages instead of one block to a 17 KB page (`matmul1400` 62 to 51 MB, same speed) *(delegated)* | Accepted | 2026-11-29 |
| [1360](1360-slice-views.md) | A slice bound to a local is read in place when its only uses are `len` and kernel operands (`type.bytes.4`, `type.coll.4`), experimental *(delegated)* | Accepted | 2026-11-29 |
| [1361](1361-decode-step-kernels.md) | Decode-step kernels: `scores_f16`, `softmax_rows`, `mix_f16`, `rms_norm`, `rope`, `silu_mul` and a two-head half-precision dot kernel (`type.bytes.38`, `type.bytes.39`), experimental *(delegated)* | Accepted | 2026-11-29 |
| [1362](1362-glob-trailing-slash-and-links.md) | `fs.glob`: a pattern ending in `/` matches directories only, and a `*` component goes through a link to a directory; `**` still does not (`std.fs.9`) *(delegated)* | Accepted | 2026-11-29 |
| [1363](1363-leaf-pages-for-strings.md) | Native heap: strings of up to 232 bytes live in leaf pages whose marks are bytes of a side table, so a collection never touches a live string (gcchurn 1.41 to 1.34 s) *(delegated)* | Accepted | 2026-11-29 |
| [1364](1364-gpu-k-quant-kernels.md) | Q6_K, Q5_K, Q3_K and Q2_K kernels on Metal in `std.gpu.quant` *(delegated)* | Accepted | 2026-11-29 |
| [1365](1365-smmla-block-kernels.md) | `smmla` (FEAT_I8MM) form of the four-token `block_u4i8` kernel on ARM64 *(delegated)* | Accepted | 2026-11-29 |
| [1367](1367-static-path-decoding-host-case-close-notify.md) | Static files percent-decode each path segment, with the refusals judged on the decoded name (`http.serve.2`, `http.file.1`); host names resolve without regard to case; a TLS connection sends `close_notify` before it closes (`std.net.13`) *(delegated)* | Accepted | 2026-11-29 |
| [1368](1368-else-block-as-a-block-value.md) | `e else name` with an indented block, as the last statement of a block whose value is used, gives `e`'s success value (err.else.7); the err.else.4 `_ :=` fix no longer breaks a match arm *(delegated)* | Accepted | 2026-11-29 |
| [1369](1369-gpu-f32-profile.md) | An f32 decode profile on the GPU, kept beside the exact binary64 one *(delegated)* | Accepted | 2026-11-30 |
| [1370](1370-gpu-prefill.md) | Prefill on the GPU: a batch of prompt tokens through the f32 profile with a token dimension in every kernel, bit-equal to decoding the tokens one at a time *(delegated)* | Accepted | 2026-11-30 |
| [1371](1371-gpu-fused-fold-kernels.md) | Fused dot and fold kernels on Metal *(delegated)* | Accepted | 2026-11-30 |
| [1372](1372-std-gaps-from-ail-llm-issues.md) | Std gaps from a browser's issues: the TLS ticket cache is scanned (concurrent resumption), a read buffer grows only when full, connect timeouts on the raw calls and websocket (`std.net.77`), `zstd` content encoding, `net.stats()` (`std.net.78`), a verified-signature cache (`std.net.79`) *(delegated)* | Accepted | 2026-11-30 |
| [1373](1373-fs-batch-mode-sync-volume-make-dir-one-read-at.md) | std.fs for archivers: `Entry.mode`, `fs.sync_volume`, `fs.make_dir_one`, `Reader.read_at`, `pread` in range reads, and an aligned `fs.map` on ARM64 Linux (`std.fs.50`-`52`, `std.file.13`) *(delegated)* | Accepted | 2026-11-30 |
| [1374](1374-map-set-clear-str-starts-with-at-regex-at-stack-left.md) | `Map.clear`, `Set.clear`, `str.starts_with_at`, `Regex.captures_at` and `find_at`, `task.stack_left` (`type.map.13`, `type.coll.39`, `type.str.22`, `std.regex.28`-`29`, `conc.task.11`); no shared `Regex` handle *(delegated)* | Accepted | 2026-11-30 |
| [1375](1375-gpu-fused-k-quant-kernels.md) | Fused dot and fold kernels for the K formats on Metal *(delegated)* | Accepted | 2026-11-30 |
| [1376](1376-ipv6-in-std-net.md) | IPv6 in `std.net`: `lookup_v6`, `lookup_all`, `[v6]` literals and URLs, `AAAA`, v6 sockets, Happy Eyeballs (std.net.85-89); `lookup` stays IPv4 *(delegated)* | Accepted | 2026-11-30 |
| [1377](1377-net-open-over-http2.md) | `net.open` offers HTTP/2: the body is the stream's DATA frames read as they arrive, the stream window credited as the program reads, `close` cancels the stream alone (`std.net.90`-`92`) *(delegated)* | Accepted | 2026-11-30 |
| [1378](1378-std-encoding.md) | `std.encoding`: the WHATWG legacy text encodings (Shift_JIS, EUC-JP, GBK, gb18030, Big5, EUC-KR, ISO-8859-x, windows-125x, UTF-16), decode, encode and a streaming decoder, tables from the Standard's own indexes (`std.encoding.1-12`) *(delegated)* | Accepted | 2026-11-30 |
| [1379](1379-std-unicode-bidi.md) | `std.unicode` gets the Unicode Bidirectional Algorithm: classes, levels, visual order, runs (`std.unicode.13-18`) *(delegated)* | Accepted | 2026-11-30 |
| [1380](1380-integer-bit-counts.md) | `leading_zeros`, `trailing_zeros` and `count_ones` on every integer type, one instruction each (`type.num.17`) *(delegated)* | Accepted | 2026-11-29 |
| [1381](1381-list-u8-copy-forward.md) | `xs.copy_forward(from, to, n)` on a `List[u8]`: the LZ match copy, forward byte order, in words (`type.bytes.45`) *(delegated)* | Accepted | 2026-11-29 |
| [1382](1382-list-u8-reads-and-common-prefix.md) | The binary reads of `bytes` on a `List[u8]` (`type.bytes.15`) and `xs.common_prefix(a, b, limit)`, the match length in words (`type.bytes.46`) *(delegated)* | Accepted | 2026-11-29 |
| [1383](1383-zeroed-list-comprehension.md) | `[0 for _ in 0..n]` and the other zero comprehensions are one zeroed allocation (`rt.list_zeroed`) *(delegated)* | Accepted | 2026-11-29 |
| [1384](1384-loop-stop-points-for-the-collector.md) | Loops are stop points for the collector: a compare and a not-taken branch per loop turn in programs that may start threads, slow path out of line (`mem.gc.2`, #1732) *(delegated)* | Accepted | 2026-11-29 |
| [1385](1385-list-i32-four-bytes.md) | Native `List[i32]` holds four bytes per element, loads sign-extend *(delegated)* | Accepted | 2026-11-30 |
| [1386](1386-accel-marked-offload.md) | `--accel=marked` and `gpu.offload`: offload of one comprehension *(delegated)* | Accepted | 2026-11-30 |
| [1387](1387-std-platform-batch-list-moves-bigint-bits-web-line-breaks-mixer-lanes.md) | List tail moves as block moves; `BigInt` bit operations and shifts (`std.bigint.11`-`12`); `unicode.line_segments_web` (`std.unicode.19`); mixer lane operations (`std.lane.14`-`16`) *(delegated)* | Accepted | 2026-11-30 |
| [1388](1388-weight-prefetch-one-token-kernels.md) | Prefetch of the weights ahead in the one-token kernels *(delegated)* | Accepted | 2026-11-30 |
| [1389](1389-multi-token-fold-exact-mode.md) | `rows_u4i8`: the assembled fold for every token count and for the three plane (exact) form *(delegated)* | Accepted | 2026-11-30 |
| [1390](1390-ref-read-as-value.md) | A `ref T` is accepted where a `T` is expected, as an implicit read of the cell with value semantics (own.ref.8) *(delegated)* | Accepted | 2026-11-30 |
| [1391](1391-enum-objects-in-the-frame.md) | Enum values that are only matched or lent live in the frame, as structs do (native.stack.5) *(delegated)* | Accepted | 2026-11-30 |
| [1392](1392-list-bounds-from-value-ranges.md) | The bounds check of a list access is dropped when its value range is below a length the branches before it gave a list whose length nothing in the function changes (native.range.4) *(delegated)* | Accepted | 2026-11-30 |
| [1393](1393-spill-cost-short-temporaries.md) | Short temporaries outrank long idle values when the allocator spills *(delegated)* | Accepted | 2026-11-30 |
| [1394](1394-block-u8i8.md) | `block_u8i8`: the block product for 8-bit rows (MLX 8-bit), read in place *(delegated)* | Accepted | 2026-11-30 |
| [1395](1395-edit-oracle-module-functions.md) | The edit oracle follows edits into the program's own modules, makes kernel-sized `List[float]`, `List[int]` and `bytes` inputs from `requires`, and compares floats by bits *(delegated)* | Accepted | 2026-11-30 |
| [1396](1396-gpu-prefill-fused-product.md) | A fused product and fold kernel for batched prefill: tried, 3 to 5 times slower, dropped *(delegated)* | Rejected | 2026-11-30 |
| [1407](1407-std-jpeg-scaled.md) | Scaled JPEG decode: `jpeg.decode_scaled` at 1/2, 1/4, 1/8, equal to libjpeg-turbo *(delegated)* | Accepted | 2026-11-30 |
| [1406](1406-lenient-png-inflate.md) | Lenient PNG and DEFLATE decoding for web data: `png.decode_lenient`, `compress.inflate_lenient`, `compress.unzlib_lenient` *(delegated)* | Accepted | 2026-11-30 |
| [1408](1408-std-image-avif-info.md) | `std.image.avif`: the AVIF container (size, depth, chroma, alpha) without a pixel decoder *(delegated)* | Accepted | 2026-11-30 |
| [1397](1397-std-gc-hint-and-stats.md) | `std.gc`: `gc.hint()` collects when half the goal is allocated, `gc.stats()` counts collections and pauses *(delegated)* | Accepted | 2026-11-30 |
| [1398](1398-std-once-constants.md) | `std.once`: process-wide `int` constants set once, `once.get` readable inside `par` *(delegated)* | Accepted | 2026-11-30 |
| [1401](1401-task-allocation-budget.md) | `task.limit_alloc(bytes)`: a per-task allocation budget; a task over it traps (`run.limit.7`) and its waiter gets `Trapped` *(delegated)* | Accepted | 2026-11-30 |
| [1403](1403-lane-mixer-vector-forms.md) | Vector forms of the mixer lane operations: `lalu`, and `List[u8]` loads and stores of an `I16x16` *(delegated)* | Accepted | 2026-11-30 |
| [1404](1404-std-net-psl-tls-proxy-fixed-limb-ecdsa.md) | `std.net.psl` from the Public Suffix List (`std.net.94`); `connect_tls` follows `HTTPS_PROXY`; ECDSA verification on fixed-limb arithmetic *(delegated)* | Accepted | 2026-11-30 |
| [1399](1399-tensor-f32-from-bytes.md) | `tensor.from_f32_le(b, shape)`: a `Tensor[f32]` from `bytes` in one copy (`std.tensor.26`), experimental *(delegated)* | Accepted | 2026-11-30 |
| [1400](1400-fs-map-shared-and-will-need-ranges.md) | `fs.map_shared(path, len)` and `fs.will_need_ranges(view, ranges)` for mapped caches (`std.fs.56`), experimental *(delegated)* | Accepted | 2026-11-30 |
| [1409](1409-rows-u4i8-bf16.md) | `rows_u4i8_bf16`: the fold of `rows_u4i8` with bfloat16 scales and biases *(delegated)* | Accepted | 2026-11-30 |
| [1410](1410-block-u4i8-three-planes.md) | `block_u4i8` with the three digit planes of one token: one pass over the weights *(delegated)* | Accepted | 2026-11-30 |
| [1402](1402-std-pick.md) | `std.pick`: run the fastest of several equal forms, timed per site, as a library, with no new syntax *(delegated)* | Accepted | 2026-11-30 |
| [1413](1413-free-run-index.md) | Large blocks take their pages from an index of the free page runs, not a walk of the page table *(delegated)* | Accepted | 2026-11-30 |
| [1414](1414-gc-tuning.md) | GC tuning: `AIL_GC_GOAL_MB`, `AIL_GC_GROWTH` and `gc.tune(goal_mb, growth)` *(delegated)* | Accepted | 2026-11-30 |
| [1416](1416-own-argument-bodies.md) | A last-use list argument is handed to a function that only copies it (MIR pass `ownarg`) *(delegated)* | Accepted | 2026-11-30 |
| [1415](1415-a64-register-blocked-f32-matmul.md) | `Tensor[f32].matmul`: a register-blocked ARM64 kernel, same bits *(delegated)* | Accepted | 2026-11-30 |
| [1411](1411-pack-planes-pack-i8.md) | `pack_planes` and `pack_i8`: activation packing for the block product on the CPU *(delegated)* | Accepted | 2026-11-30 |
| [1418](1418-parked-registers-are-the-callers.md) | The registers a parking thread publishes are its caller's, whatever the routine's code uses (`gc_regs` reads the save slots); mem.gc.10 *(decided by AI)* |
| [1417](1417-f32-tree-profile.md) | The f32 profile: sums as trees, `rows_u4i8_f32`, one kernel a product *(delegated)* | Accepted | 2026-11-30 |
| [1434](1434-std-font.md) | `std.font`: font metrics, cmap, kerning and variable advances in std *(delegated)* | Accepted | 2026-12-01 |
| [1436](1436-derive-generated-constants.md) | A derive generator may write a top-level constant (amends `ct.gen.1`) *(delegated)* | Accepted | 2026-12-01 |
| [1420](1420-enum-variant-field-default.md) | A variant without fields is a struct field default (amends `type.struct.8`) *(delegated)* | Accepted | 2026-11-30 |
| [1419](1419-device-tree-sums.md) | The device kernels of the f32 profile sum as trees (std.gpu.43) *(delegated)* | Accepted | 2026-11-30 |
| [1447](1447-u64-mul-hi.md) | `u64.mul_hi`: the high half of a 64-bit product (type.num.22) *(delegated)* | Accepted | 2026-12-01 |
| [1441](1441-first-request-speed.md) | `TCP_NODELAY`, side-by-side HTTP/1.1 dials, `net.preconnect` (std.net.95), set-based `psl` *(delegated)* | Accepted | 2026-12-01 |
| [1438](1438-std-gpu-token-decoder.md) | `std.gpu.token`: a decode token in one command buffer (std.gpu.45 to std.gpu.49) *(delegated)* | Accepted | 2026-12-01 |
| [1427](1427-one-digit-pack-correction.md) | The one-digit activation pack carries a rounding correction (std.gpu.44) *(delegated)* | Accepted | 2026-12-01 |
| [1424](1424-struct-fields-in-enum-objects.md) | Native enums: a variant field that is a struct of numbers and texts is stored in the enum object, not as a pointer to its own block *(delegated)* | Accepted | 2026-12-01 |
| [1423](1423-empty-lists-share-an-element-block.md) | Native lists: an empty list shares an element block with no room instead of allocating one, so `[]` is one heap block *(delegated)* | Accepted | 2026-11-30 |
| [1426](1426-byte-dot-loops.md) | Byte dot loops (`s += a.u8(i) * b.i8(i)`) run as one `rt.bytes_dot` call behind exact-trap guards (native.vec.9) *(delegated)* | Accepted | 2026-11-30 |
| [1428](1428-fast-cores-on-linux-and-windows.md) | The fast cores are read on Linux and Windows; the pool stays whole there until a hybrid machine has timed it (`conc.par.26`) *(delegated)* | Accepted | 2026-12-01 |
| [1435](1435-wide-regions-use-efficiency-cores.md) | Long regions use the efficiency cores too, learned per site, fast cores as the baseline (`conc.par.27`) *(delegated)* | Accepted | 2026-12-01 |
| [1422](1422-regex-line-terminator-flag.md) | `(?l)`: JavaScript line terminators in `std.regex` (`std.regex.30`) *(delegated)* | Accepted | 2026-11-30 |
| [1431](1431-float-tanh-erf.md) | `x.tanh()` and `x.erf()` on `float`, fdlibm ports, experimental (type.num.21) *(delegated)* | Accepted | 2026-12-01 |
| [1433](1433-avif-decoder-av1-intra.md) | An AV1 intra-frame decoder for `std.image.avif`; tables generated from the AV1 specification *(delegated)* | Accepted | 2026-12-01 |
| [1425](1425-enum-variant-in-header.md) | Native enums: the variant index of an enum of up to 128 variants lives in the object's header word, so a one-field variant is 16 bytes, not 32 *(delegated)* | Accepted | 2026-12-01 |
| [1430](1430-nibble-dot-loops.md) | Packed 4-bit dot loops run as one `dot_u4i8` kernel call (native.vec.10) *(delegated)* | Accepted | 2026-12-01 |
| [1429](1429-time-context-switches.md) | `time.voluntary_switches` and `time.involuntary_switches` (`std.time.6`) *(delegated)* | Accepted | 2026-12-01 |
| [1432](1432-vector-tanh-erf.md) | `tanh` and `erf` in vector lanes, bit-exact (native.vec.11) *(delegated)* | Accepted | 2026-12-01 |
| [1437](1437-fused-rows-and-token-lanes.md) | Fused `rows_u4i8` kernels, the lanes of several tokens, assembled packing (type.bytes.51-52; amends 1389) *(delegated)* | Accepted | 2026-12-01 |
| [1440](1440-std-app-font-weight-variations-presented.md) | `std.app`: numeric weight and `font-variation-settings` on text (`StrStyled`, `Measure`) and the `presented` event *(delegated)* | Accepted | 2026-12-01 |
| [1621](1621-std-app-menu-entries.md) | `std.app`: structured menus, with separators, headings, check marks and disabled items (`Popup.entries`) *(delegated)* | Accepted | 2026-12-19 |
| [1439](1439-attention-kernels-and-fused-prefetch.md) | `mix_f16` and `scores_f16` kernels (`rt.vec_mix16h`, `rt.vec_dots16h`, same bits) and a 16 K prefetch in the fused rows kernels on x86-64 *(delegated)* | Accepted | 2026-12-01 |
| [1442](1442-list-u8-in-place-stores.md) | In-place stores on a `List[u8]`: `xs.set_u16_le(at, v)` and its kin (type.bytes.53) *(delegated)* | Accepted | 2026-12-01 |
| [1443](1443-to-float-sign-and-bare-point.md) | `to_float` reads a leading `+` and a bare point (amends `type.num.8`, ADR 0130) *(delegated)* | Accepted | 2026-12-01 |
| [1444](1444-clock-and-sleep-cost.md) | `time.mono_ns` without an environment scan; `sleep_ms` lends its worker (#2000, #1996) *(delegated)* | Accepted | 2026-12-01 |
| [1445](1445-char-offset-memo.md) | Slicing a large non-ASCII string continues from the last offset found (#1985) *(delegated)* | Accepted | 2026-12-01 |
| [1446](1446-vdso-clock.md) | The Linux clocks call the vDSO through `ffi_ccall` (#2000; extends 1444) *(delegated)* | Accepted | 2026-12-01 |
| [1450](1450-escape-analysis-stages.md) | Escape analysis for #1974: report what stays on the heap, then widen SROA and stack allocation *(delegated)* | Accepted | 2026-12-01 |
| [1449](1449-take-over-an-overwritten-field.md) | A binding takes a field's object when the next statement overwrites the field (#1987) *(delegated)* | Accepted | 2026-12-01 |
| [1448](1448-gpu-fast-float-product.md) | A fast float mode for the 4-bit GPU product (std.gpu.52) *(delegated)* | Accepted | 2026-12-01 |
| [1454](1454-pack-bool-fields.md) | Pack the `bool` fields of structs with 17 or more fields into flag slots (#1977 part 2, #2057) *(delegated)* | Accepted | 2026-12-01 |
| [1452](1452-rows-q4k-fused.md) | One-token `rows_q4_k`: sums and fold in one kernel, three raw digit planes accepted (amends 1346, type.bytes.33) *(delegated)* | Accepted | 2026-12-01 |
| [1453](1453-rows-q6k.md) | `ys.rows_q6_k`: one token of Q6_K rows, sums and fold in one call (type.bytes.54) *(delegated)* | Accepted | 2026-12-01 |
| [1455](1455-gpu-kquant-float-products.md) | `std.gpu.kquant`: float products of GGUF Q4_K and Q6_K matrices (std.gpu.53) *(delegated)* | Accepted | 2026-12-01 |
| [1456](1456-gpu-token-overhead.md) | Single-token GPU overhead: encoder, command buffers, the std.mem table (std.gpu.50) *(delegated)* | Accepted | 2026-12-01 |
| [1458](1458-par-learn-line-25us.md) | A region learned too small for the pool is one under 25 us in order, not 80 us (amends 1317, conc.par.21) *(delegated)* | Accepted | 2026-12-01 |
| [1459](1459-gpu-stream-products.md) | The float products in short runs of loads a thread: 13.05 to 11.64 ms a token on the M2 (std.gpu.52) *(delegated)* | Accepted | 2026-12-02 |
| [1460](1460-gpu-token-ahead.md) | The next GPU token encoded while this one runs, one command buffer a token (std.gpu.50) *(delegated)* | Accepted | 2026-12-02 |
| [1461](1461-gpu-kquant-stream-products.md) | The Q4_K and Q6_K GPU products in the stream form (std.gpu.53) *(delegated)* | Accepted | 2026-12-02 |
| [1462](1462-gpu-attention-short-runs.md) | A head's GPU attention in short runs of loads: 10.90 ms a token on the M2 (std.gpu.50) *(delegated)* | Accepted | 2026-12-02 |
| [1463](1463-rows-q6k-fast.md) | `ys.rows_q6_k_fast`: opt-in fast Q6_K rows, one activation scale a super-block, single precision (type.bytes.55) *(delegated)* | Accepted | 2026-12-02 |
| [1469](1469-rows-q4k-planes.md) | `ys.rows_q4_k_planes`: Q4_K rows for up to five prompt tokens of three digit planes, the sums and fold in the runtime's kernels (type.bytes.56) *(delegated)* | Accepted | 2026-12-03 |
| [1471](1471-std-sched.md) | `std.sched`: compute units and a learned row split between them, bus-aware, with no probing tax (std.sched.1 to std.sched.8) *(delegated)* | Accepted | 2026-12-03 |
| [1486](1486-gpu-simd-row-kernels.md) | SIMD-group row kernels (float sums in lane-stride then tree order under `--accel`) and `f16_le`/`bf16_le` reads in offloaded kernels (std.gpu.6) *(delegated)* | Accepted | 2026-12-03 |
| [1464](1464-heap-goal-held-to-free-memory.md) | Linux: a heap goal above 256 MiB is held so the heap fits in three quarters of the memory it holds plus `MemAvailable`; never below one times live *(delegated)* | Accepted | 2026-12-02 |
| [1465](1465-gpu-mapped-weights.md) | GPU weights from a mapped file with no `bytes` copies (std.gpu.54) *(delegated)* | Accepted | 2026-12-02 |
| [1468](1468-gpu-float-batched-product.md) | The float batched product of GPU prefill, and its attention in one job (std.gpu.55) *(delegated)* | Accepted | 2026-12-03 |
| [1476](1476-gpu-small-prefill-batches.md) | Small GPU prefill batches: `gemv_t`, tiles of 16 and 32 x 128 (std.gpu.55) *(delegated)* | Accepted | 2026-12-03 |
| [1477](1477-gpu-kquant-prefill.md) | GGUF K-quant matrices in the GPU Prefiller: the tiled product unpacking Q4_K and Q6_K blocks (std.gpu.55) *(delegated)* | Accepted | 2026-12-03 |
| [1470](1470-i8-kv-cache.md) | An 8-bit key and value cache: Q8_0 blocks, an exact writer `push_q8_0` and the value mix `mix_q8_0` (type.bytes.57) *(delegated)* | Accepted | 2026-12-03 |
| [1487](1487-gpu-tree-verification.md) | Tree verification in the GPU Prefiller: a position and an ancestor mask a token, `keep` for the accepted branch (std.gpu.51) *(delegated)* | Accepted | 2026-12-03 |
| [1451](1451-std-neural-core-ml.md) | `std.neural`: the Apple Neural Engine through Core ML, from AIL (std.neural.1 to std.neural.13) *(delegated)* | Accepted | 2026-12-01 |
| [1466](1466-core-topology-and-spare-pool.md) | `task.cores_fast/slow/logical` and a spare pool on the cores the default pool does not use (conc.par.28) *(delegated)* | Accepted | 2026-12-02 |
| [1467](1467-neural-decode-session.md) | `std.neural` decode session: on-device pick head, `Session.feed`/`truncate`/`submit`, `engine`, compiled-model cache (std.neural.21 to 26) *(delegated)* | Accepted | 2026-12-02 |
| [1472](1472-guide-checker-as-a-library.md) | `compiler/guide`: what may follow an unfinished program, a stable library for guided decoding (Earley over grammar.ebnf) *(delegated)* | Accepted | 2026-12-03 |
| [1473](1473-traps-of-fallible-tasks-are-trapped.md) | A trap in a task whose function can fail is its `Trapped` failure (`wait`, `wait_all`), and `t.wait()?` passes `Trapped` on instead of ending the program (amends conc.task.6, conc.task.8, native.task.1; kksimp/ail#1742) *(delegated)* | Accepted | 2026-12-03 |
| [1484](1484-pack-i8-rows.md) | `pack_i8_rows`: 8-bit activation packing in the GGUF rows order, with a `mid` correction (type.bytes.58) *(delegated)* | Accepted | 2026-12-03 |
| [1485](1485-prove-lanes-range-report.md) | `ail prove --lanes`: what byte ranges bought in lane kernels; `from_list` of literals is constant (prove.cmd.3) *(delegated)* | Accepted | 2026-12-03 |
| [1488](1488-mid-size-blocks-from-thread-cache.md) | With threads, 10 to 14 KiB blocks come from the running thread's cache, a refill takes several (amends conc.par.24) *(delegated)* | Accepted | 2026-12-03 |
| [1489](1489-vector-max-min-sqrt.md) | `max`, `min` and `sqrt` of `float` in vector lanes, bit-exact (native.vec.12) *(delegated)* | Accepted | 2026-12-03 |
| [1539](1539-std-net-acme.md) | `std.net.acme`: an ACME client for automatic HTTPS (RFC 8555, 8737, 9773) *(delegated)* | Accepted | 2026-12-04 |
| [1474](1474-list-u8-reads-in-registers.md) | `List[u8]` word reads keep the list in registers and join native.bce.21; `common_prefix` compares its first word inline *(delegated)* | Accepted | 2026-12-03 |
| [1475](1475-sized-integer-bit-methods.md) | Bit methods and operators on the sized integers, in the type's width (type.num.23) *(delegated)* | Accepted | 2026-12-03 |
| [1479](1479-straight-line-list-headers.md) | Straight-line list accesses read the list header once (native.bce.22) *(delegated)* | Accepted | 2026-12-03 |
| [1480](1480-lane-load-keeps-length-facts.md) | A lane load of a `List[u8]` keeps the list's length facts; its range test follows a dominating length test (native.range.4) *(delegated)* | Accepted | 2026-12-03 |
| [1483](1483-field-lists-before-guards.md) | Field lists before the bounds guards; stepped `bytes` reads in the guard (native.bce.20, native.bce.21) *(delegated)* | Accepted | 2026-12-03 |
| [1498](1498-tensor-matmul-quantized-rows.md) | `w.matmul_q(kind, m, x)`: a `Tensor[f32]` product that reads quantized weight rows (std.tensor.28) *(delegated)* | Accepted | 2026-12-04 |
| [1490](1490-lane-min-max-abs-i32-lists.md) | Lane `min`, `max` and `abs`, and `List[i32]` lane loads and stores (std.lane.18, std.lane.19) *(delegated)* | Accepted | 2026-12-03 |
| [1491](1491-gpu-attention-split.md) | The decode step's attention split over threadgroups from position 640 (std.gpu.50) *(delegated)* | Accepted | 2026-12-04 |
| [1494](1494-gpu-cuda-host-ptx.md) | `std.gpu` on NVIDIA: a CUDA driver host and a SPIR-V to PTX translator; `|` alternatives in an `extern c` library string (std.gpu.58, ffi.load.1) *(delegated)* | Accepted | 2026-12-04 |
| [1495](1495-gpu-vulkan-windows-device-memory.md) | `std.gpu` on Windows (`vulkan-1.dll`) and weights in device memory on discrete GPUs (std.gpu.59) *(delegated)* | Accepted | 2026-12-04 |
| [1496](1496-gpu-accel-vulkan-spirv.md) | `--accel` on Linux and Windows: the offloaded comprehension as SPIR-V on Vulkan (std.gpu.60) *(delegated)* | Accepted | 2026-12-04 |
| [1499](1499-data-range-scan-budget.md) | A data-range scan reads no more elements than its loop nest has passes (native.bce.12) *(delegated)* | Accepted | 2026-12-04 |
| [1492](1492-gpu-vector-put.md) | `gpu.Vec.put`: an offloaded comprehension writes a vector in place (std.gpu.57) *(delegated)* | Accepted | 2026-12-04 |
| [1493](1493-gpu-offload-by-work.md) | GPU offload is decided by work (threads times the emitter's per-thread cost), not by thread count (amends std.gpu.6) *(delegated)* | Accepted | 2026-12-04 |
| [1497](1497-unicode-general-category.md) | `std.unicode` general category: `category(c)`, `is_letter`, `is_mark`, `is_number`, `is_punct`, `is_symbol` (`std.unicode.20-21`) *(delegated)* | Accepted | 2026-12-04 |
| [1530](1530-conn-send-file.md) | `Conn.send_file`: zero-copy file sends on a connection (std.net.96) *(delegated)* | Accepted | 2026-12-04 |
| [1531](1531-tls-certs-from-text-and-sni.md) | TLS certificates from text, SNI over many certificates, `set_certs` (std.net.97) *(delegated)* | Accepted | 2026-12-04 |
| [1532](1532-tls-server-session-tickets.md) | Session tickets and resumption on the TLS server, `c.resumed()` (std.net.98) *(delegated)* | Accepted | 2026-12-04 |
| [1533](1533-tls12-on-the-server.md) | TLS 1.2 on the TLS server: opt-in `allow_tls12`, ECDHE and AEAD only, `c.tls_version()` (std.net.99) *(delegated)* | Accepted | 2026-12-04 |
| [1534](1534-tls-acme-challenge-certificates.md) | ACME TLS-ALPN-01 challenge certificates on the TLS server, picked by `acme-tls/1` and exact name (std.net.100) *(delegated)* | Accepted | 2026-12-04 |
| [1535](1535-tls-ocsp-stapling.md) | OCSP stapling on the TLS server: `l.set_ocsp(i, response)`, checked against the certificate, TLS 1.3 and 1.2 (std.net.101) *(delegated)* | Accepted | 2026-12-04 |
| [1536](1536-tls-client-certificates.md) | Client certificates on the TLS server (mTLS): `l.verify_clients(roots, required)`, `c.client_cert()`, `c.client_name()`, no resumption (std.net.102) *(delegated)* | Accepted | 2026-12-04 |
| [1503](1503-tls-listener-suites.md) | `l.tls_suites(names)`: a TLS listener's cipher suites in the server's order (std.net.104) *(delegated)* | Accepted | 2026-12-04 |
| [1505](1505-quic-tls-handshake.md) | `net.quic_tls`: the TLS server handshake for QUIC, CRYPTO bytes in and out, secrets per level (std.net.105-107) *(delegated)* | Accepted | 2026-12-04 |
| [1507](1507-windows-transmitfile.md) | Windows `send_file` through `TransmitFile` from mswsock.dll (amends std.net.96) *(delegated)* | Accepted | 2026-12-04 |
| [1510](1510-tls-client-options.md) | TLS client options: `net.tls_options()` and `connect_tls_with` (std.net.112-113) *(delegated)* | Accepted | 2026-12-04 |
| [1511](1511-listener-start-tls.md) | `Listener.start_tls`: TLS on a listener the program already has (std.net.114) *(delegated)* | Accepted | 2026-12-04 |
| [1512](1512-on-demand-tls.md) | On-demand TLS: `Listener.on_demand(wait_ms)` and `unknown_name(ms)` (std.net.115-116) *(delegated)* | Accepted | 2026-12-04 |
| [1500](1500-rows-q5-0-mxfp4.md) | `rows_q5_0`, `rows_mxfp4`, `sums_q5_0`, `sums_mxfp4`: the Q5_0 and MXFP4 blocks of mixture-of-experts GGUF files, AVX2 and `sdot` kernels (type.bytes.61) *(delegated)* | Accepted | 2026-12-04 |
| [1502](1502-io-redirect-stderr.md) | `io.redirect_stderr(path, append)`: standard error reopened on a log file (std.io.9) *(delegated)* | Accepted | 2026-12-04 |
| [1504](1504-quic-crypto.md) | QUIC packet protection in `std.crypto`: explicit-nonce AEAD, header protection mask, HKDF with TLS labels (std.crypto.12-14) *(delegated)* | Accepted | 2026-12-04 |
| [1513](1513-crlf-checkouts.md) | CRLF checkouts: `ail fmt` keeps a file's line endings (tool.fmt.1), golden comparisons read CRLF as LF (amends test.golden.3) *(delegated)* | Accepted | 2026-12-04 |
| [1514](1514-rows-q5k.md) | `ys.rows_q5_k`: fused Q5_K rows, one token in one kernel on x86-64 and ARM64 (type.bytes.62) *(delegated)* | Accepted | 2026-12-04 |
| [1542](1542-rows-kquant-avx2.md) | One-token K-quant rows on x86-64 without AVX-VNNI: AVX2 forms of the fused kernels, `AIL_VNNI=0` *(delegated)* | Accepted | 2026-12-05 |
| [1547](1547-matmul-q-kernels.md) | `w.matmul_q`: vector dequantising kernels on x86-64 and ARM64, 16 rows a vector for 8 or fewer columns (amends std.tensor.28) *(delegated)* | Accepted | 2026-12-07 |
| [1506](1506-conn-local-address.md) | `Conn.local`: the local address of a connection (std.net.108) *(delegated)* | Accepted | 2026-12-04 |
| [1508](1508-unix-domain-sockets.md) | Unix-domain sockets: `net.connect_unix`, `connect_unix_within`, `listen_unix` (std.net.109-110) *(delegated)* | Accepted | 2026-12-04 |
| [1509](1509-net-relay.md) | `net.relay`: a two-way copy between connections for tunnels (std.net.111) *(delegated)* | Accepted | 2026-12-04 |
| [1520](1520-thread-constant-edges.md) | Edges that pass a constant skip a join that only compares it (native.thread.1) *(delegated)* | Accepted | 2026-12-05 |
| [1521](1521-x64-float-memory-operands.md) | x86-64 float operations read pool constants and spilled operands as memory operands; +0.0 by `vxorpd` (native.memop.1) *(delegated)* | Accepted | 2026-12-05 |
| [1515](1515-mutex-in-place-poison.md) | `with` changes a mutex's value in place; a trap inside it poisons the mutex until `set` (amends conc.share.5, conc.share.6) *(delegated)* | Accepted | 2026-12-04 |
| [1501](1501-gpu-msl-to-spirv.md) | std.gpu's MSL kernels on Vulkan: the Metal Shading Language translated to SPIR-V in AIL (`std.gpu.msl`, std.gpu.61) *(delegated)* | Accepted | 2026-12-04 |
| [1537](1537-listen-options.md) | `net.listen_with`: backlog, `SO_REUSEPORT`, adopting an inherited listener, `l.fd()` (std.net.103) *(delegated)* | Accepted | 2026-12-04 |
| [1538](1538-drop-privileges.md) | `proc.drop_privileges(user, group)`: a root server gives root up after binding (std.proc.16) *(delegated)* | Accepted | 2026-12-04 |
| [1517](1517-os-service.md) | `os.service(name)`: run as a Windows service; stop and shutdown arrive as `"TERM"` on `os.signals`, the exit status is reported (std.os.6-7) *(delegated)* | Accepted | 2026-12-04 |
| [1516](1516-tasks-park-on-their-worker.md) | A task sleeping on a pool worker gives the worker back: its stack is copied out and back on the same worker; socket, process, stdin and timed channel waits park too, on by default (conc.task.12, conc.task.13) *(delegated)* | Accepted | 2026-12-04 |
| [1518](1518-self-recursion-three-levels.md) | Small self-recursive functions are unrolled up to three levels, within 480 instructions, and the remaining self calls get the callee's leaf test in front (amends 0890 pass 3) *(delegated)* | Accepted | 2026-12-05 |
| [1519](1519-interpolation-builder-once.md) | An interpolation finds its text builder once; a lone `int` hole is `rt.fmt_int`, written two digits at a time *(delegated)* | Accepted | 2026-12-05 |
| [1522](1522-branch-compare-at-branch.md) | A branch on an integer comparison that would not fuse recomputes it at the end of its block (native.branch.1) *(delegated)* | Accepted | 2026-12-05 |
| [1525](1525-list-int-width.md) | `List[int]` stays 8 bytes: no run-time adaptive width; sized lists are the fast opt-in; compile-time narrowing where proven (resolves OQ-145) | Accepted | 2026-12-05 |
| [1524](1524-fused-loop-bounds.md) | Two bounds on one loop counter become one test (native.bce.23) *(delegated)* | Accepted | 2026-12-05 |
| [1529](1529-parallel-sweep.md) | Native: the parked threads help sweep on heaps of 32 MB and more, ranges joined in page order *(delegated)* | Accepted | 2026-12-05 |
| [1526](1526-i32-lanes.md) | `List[i32]` element loops run in 32-bit vector lanes, eight elements a pass, traps unchanged (native.vec.13) *(delegated)* | Accepted | 2026-12-05 |
| [1528](1528-unrolled-nests-block-guard.md) | Small counted nests unroll whole; one length test per block of constant indexes; pairs at constant indexes (native.bce.24) *(delegated)* | Accepted | 2026-12-05 |
| [1543](1543-runtime-parsed-on-demand.md) | The native runtime's function bodies are lexed and parsed only when a program reaches them; executables unchanged *(delegated)* | Accepted | 2026-12-05 |
| [1540](1540-lazy-sweep.md) | Native: the allocator sweeps the pages a collection leaves, a few at a time; the next collection, a full heap and `gc.stats()` end it *(delegated)* | Accepted | 2026-12-05 |
| [1541](1541-low-pause-collector.md) | Native: a low-pause collector (SATB marking in slices, store barrier), chosen automatically for programs that serve; `--gc` and the `ail.pkg` key override it | Accepted | 2026-12-05 |
| [1545](1545-detached-process-udp-adoption.md) | `proc.start_detached` and UDP adoption (`net.udp_with`, `u.fd()`): binary upgrades that keep their sockets (std.proc.17, std.net.117, std.net.118) *(delegated)* | Accepted | 2026-12-07 |
| [1544](1544-env-set.md) | `env.set(name, value)` and `env.unset(name)`: a program changes its own environment, so a configuration file can drive `std.log` (std.env.7-8) *(delegated)* | Accepted | 2026-12-07 |
| [1546](1546-jpeg-xl-decoder.md) | A JPEG XL decoder for `std.image`, written from the format description; modular frames first *(delegated)* | Accepted | 2026-12-07 |
| [1548](1548-pool-workers-stay-awake.md) | Pool workers stay awake between back-to-back parallel regions: a lost race looks again, a running region counts, a wake only past the spinners, `LOCK_LOOKS` 2048 *(delegated)* | Accepted | 2026-12-07 |
| [1478](1478-empty-tables-allocate-on-first-insert.md) | Native maps: an empty `Map` or `Set` points its arrays at one shared zero block and makes them at the first insert (mem.layout.5) *(delegated)* | Accepted | 2026-12-03 |
| [1481](1481-small-struct-fields-in-place.md) | A small struct field is stored in its parent struct's slots (mem.layout.6) *(delegated)* | Accepted | 2026-12-03 |
| [1482](1482-list-fields-in-place.md) | A struct's list field keeps its header words in the struct (mem.layout.7) *(delegated)* | Accepted | 2026-12-03 |
| [1549](1549-park-repoll-before-sleep.md) | A task alone on its worker polls its descriptors again for up to 25 us before it parks *(delegated)* | Accepted | 2026-12-07 |
| [1550](1550-http2-extended-connect.md) | HTTP/2 extended CONNECT and tunnel streams; `net.wait_readable` (std.net.119, std.net.http2.17-18) *(delegated)* | Accepted | 2026-12-07 |
| [1551](1551-http2-parallel-handlers.md) | HTTP/2 stream handlers in tasks of their own: `ServeOpts.parallel`, one reader task, requests and replies over channels (std.net.http2.19) *(delegated)* | Accepted | 2026-12-07 |
| [1552](1552-gpu-prefill-attention-split.md) | A prefill batch's attention past position 2048 in the decode step's split shape, `nc` parts a head, trees too (std.gpu.51, std.gpu.55) *(delegated)* | Accepted | 2026-12-07 |
| [1553](1553-deferred-tls-handshake.md) | Deferred server TLS handshakes: TLS after a PROXY protocol header (std.net.120-121) *(delegated)* | Accepted | 2026-12-09 |
| [1554](1554-quic-tls-client.md) | The QUIC TLS client handshake: `net.quic_tls_client` (std.net.122-124) *(delegated)* | Accepted | 2026-12-09 |
| [1555](1555-quic-session-tickets-and-0rtt.md) | QUIC session tickets and 0-RTT on `net.QuicTls`, single-use tickets for early data (std.net.125-127) *(delegated)* | Accepted | 2026-12-09 |
| [1556](1556-dot-f32-bf16-bytes.md) | `xs.dot_f32_le(b)` and `xs.dot_bf16_le(b)`: `dot` against single and bfloat16 numbers in `bytes`, read in place (type.bytes.63-64) *(delegated)* | Accepted | 2026-12-09 |
| [1560](1560-gc-pause-counts-held-threads.md) | Runtime: a collection's pause counts once for each pool thread it holds in the heap goal's share, and a pool's floor may widen to 32 MiB times its threads (at most 256 MiB) *(delegated)* | Accepted | 2026-12-10 |
| [1557](1557-jxl-oxide-may-be-ported.md) | JPEG XL: jxl-oxide may be read and ported for splines, noise, PQ and the `jbrd` JPEG rebuild; libjxl stays the oracle (std.jxl.11) | Accepted | 2026-12-10 |
| [1559](1559-inline-allocation-fast-path.md) | Small constant-size allocations in loops take the allocation cache in the caller's code, falling back to the runtime call (native.alloc.1) *(delegated)* | Accepted | 2026-12-10 |
| [1561](1561-no-young-generation.md) | Native: no young generation on the non-moving collector; a sticky-mark-bit prototype was slower on every program measured and needed an insertion barrier at every pointer store (#1974) *(delegated)* | Accepted | 2026-12-10 |
| [1562](1562-fold-target-at-code-generation.md) | Native: `target()` is folded to the build target's code before code generation, dropping the other systems' runtime arms (#1974) *(delegated)* | Accepted | 2026-12-10 |
| [1563](1563-heap-floor-doubles-while-data-grows.md) | Heap goal: the floor doubles at once while more than half of each cycle's allocation survives; `gc.tune(0, …)` drops a least at once (#1974) *(delegated)* | Accepted | 2026-12-12 |
| [1564](1564-attend-f16-single-precision.md) | `out.attend_f16(...)`: a block of query rows' attention over a half-precision cache in `f32` with fused multiply-adds, the same bits on x86-64 and ARM64 (type.bytes.65) *(delegated)* | Accepted | 2026-12-10 |
| [1567](1567-rows-q3k-q2k.md) | `ys.rows_q3_k` and `ys.rows_q2_k`: fused Q3_K and Q2_K rows, one token in one kernel on x86-64 and ARM64 (type.bytes.67) *(delegated)* | Accepted | 2026-12-12 |
| [1569](1569-rows-iq4-nl-iq4-xs.md) | `rows_iq4_nl`, `rows_iq4_xs`, `sums_iq4_nl`, `sums_iq4_xs`: the non-linear 4-bit IQ4_NL and IQ4_XS blocks of GGUF files, AVX2 and `sdot` kernels (type.bytes.69) *(delegated)* | Accepted | 2026-12-12 |
| [1575](1575-rows-tq2-0.md) | `rows_tq2_0`, `sums_tq2_0`: the ternary TQ2_0 blocks of GGUF files read in place, AVX2 and `sdot` kernels (type.bytes.75) *(delegated)* | Accepted | 2026-12-12 |
| [1573](1573-rows-iq2.md) | IQ2_XXS, IQ2_XS and IQ2_S rows: `rows_iq2_*` with a codebook table assembled in the code, AVX2 and `sdot` kernels (#2583) *(delegated)* | Accepted | 2026-12-12 |
| [1574](1574-rows-iq3-iq1.md) | IQ3_XXS, IQ3_S, IQ1_S and IQ1_M rows: `rows_iq3_*` and `rows_iq1_*` on the IQ2 kernels' shape, AVX2 and `sdot` kernels (#2583) *(delegated)* | Accepted | 2026-12-12 |
| [1565](1565-format-spec-g.md) | Format specification `g`: `.N` significant digits, fixed or exponent form, exponent written as `e` writes it (`e6`, not `e+06`) *(delegated)* | Accepted | 2026-12-12 |
| [1576](1576-os-memory.md) | `os.memory()`: the machine's physical memory in bytes *(delegated)* | Accepted | 2026-12-13 |
| [1577](1577-short-mac-final-gate.md) | The Mac runs a short final gate (`mac-gate.sh --final`, `tools/gate/mac-final.txt`) after the full suites are green on the same head on Linux and Windows; tags still run the full Mac gate *(designer)* | Accepted | 2026-12-13 |
| [1578](1578-word-key-tables-and-pointer-free-entries.md) | Maps and sets of numbers keep their entries in a block the collector does not read, and a word key hashes, probes and inserts in one call (native.map.2; amends native.map.1) *(delegated)* | Accepted | 2026-12-16 |
| [1580](1580-str-bytes-in-place.md) | `s.to_bytes()` read in place, `b[a..b].to_str()` and `bytes.from_list(xs).to_str()` in one copy (`AIL_OPT_OFF=strbytes`) *(delegated)* | Accepted | 2026-12-16 |
| [1582](1582-rows-q6k-sb.md) | `ys.rows_q6_k_sb(...)`: Q6_K prompt blocks with one activation scale a super-block, folded in double, the same bits everywhere (type.bytes.80) *(delegated)* | Accepted | 2026-12-13 |
| [1583](1583-attend-f16-keys-in-lanes-soft-cap.md) | `attend_f16` scores fused in order with keys across lanes (no reductions), and a soft cap argument (type.bytes.65) *(delegated)* | Accepted | 2026-12-13 |
| [1584](1584-scores32-half-weights.md) | `sc.scores32_f16(...)` and `scores32_bf16`: `scores_f16`'s numbers in `f32` with `attend_f16`'s dot, one kernel on x86-64 and ARM64 with the same bits (type.bytes.77) *(delegated)* | Accepted | 2026-12-13 |
| [1596](1596-step-pool.md) | `AIL_POOL=step`: workers and the caller of a region look for the next region for 3 ms, yielding once in 256 looks, so a model step's regions find them awake (conc.par.22) *(delegated)* | Accepted | 2026-12-13 |
| [1587](1587-open-questions-closed-2026-12-16.md) | Twenty-one open questions closed (OQ-006 to OQ-144): no `a?.b`, public fns declare errors, associated types and type parameters both, `[T unique]` opt-out, no loop invariants, methods on distinct types keyed by declared type *(designer)* | Accepted | 2026-12-16 |
| [1581](1581-lazy-key-cache-block.md) | A `str`-keyed table's key cache is a block of its own, shared and empty until a lookup first finds a key: an empty `Map[str, _]` goes from 523 to about 205 instructions (native.map.3; amends native.map.1 and ADR 0936) *(delegated)* | Accepted | 2026-12-16 |
| [1597](1597-lines-walk-in-place.md) | `for line in s.lines()` walks the text in place, one line a turn (`AIL_OPT_OFF=lineswalk`) *(delegated)* | Accepted | 2026-12-16 |
| [1599](1599-f32-exp-lanes.md) | `exp` of an `f32` (std.gpu.26's `exp32`) and its single-precision lanes; `f32` math over `List[float]` in single-precision lanes (type.num.20, native.vec.14) *(delegated)* | Accepted | 2026-12-18 |
| [1598](1598-attend-f16-alibi.md) | `attend_f16` and `attend_q8_0` take an ALiBi slope (type.bytes.65) *(delegated)* | Accepted | 2026-12-18 |
| [1606](1606-held-pool.md) | `task.hold(on)`: the workers stay with the main thread's regions, each region shared out in fixed blocks a thread, unstarted chunks taken by idle threads (conc.par.30) *(delegated)* | Accepted | 2026-12-18 |
| [1620](1620-audio-float-routes-and-input-stream.md) | The audio host takes float stream writes, counts output changes on the stream status, and records continuously (`input_open`, `input_read`) *(delegated)* | Accepted | 2026-12-19 |
| [1651](1651-fs-prefault.md) | `fs.prefault(view, at, n)` pages a range of a view in before it returns (`MADV_POPULATE_READ` on Linux, a page-by-page read elsewhere) and answers the bytes it covered (std.fs.58) *(delegated)* | Accepted | 2026-12-19 |
| [1648](1648-pitch-retune.md) | `pitch.retune`: PSOLA pitch map on the `dio` + `stonemask` track, formants kept, zeros give the input back (std.audio.40) *(delegated)* | Accepted | 2026-12-19 |
| [1649](1649-app-open-reveal-awake-swap.md) | `app.open_url`, `app.reveal`, `app.keep_awake` host lines (std.app.47-49) and `os.swap_used()` (std.os.9) *(delegated)* | Accepted | 2026-12-19 |
| [1654](1654-std-plist.md) | `std.plist`: binary and XML property lists read as `Json` (std.plist.1-2) *(delegated)* | Accepted | 2026-12-19 |
| [1652](1652-attend-f16-keys-by-feature.md) | `attend_f16_t`: `attend_f16` over a cache with keys by feature and values by position, the kernel's own layouts, so no block is transposed; same bits (type.bytes.99) *(delegated)* | Accepted | 2026-12-19 |
| [1655](1655-scores32-singles-heads.md) | `scores32_*_singles`: `scores32_f16`/`bf16`/`f32` with the heads as a `List[f32]`, read where they are, no rounding copy a call; same bits (type.bytes.77) *(delegated)* | Accepted | 2026-12-20 |
| [1623](1623-audio-file-writers.md) | WAV writers of every kind in FFmpeg's layout (`std.audio.wav`), every kind read by `decode_wav`, and a FLAC encoder at FFmpeg's default level on all cores (`std.audio.flac`) *(delegated)* | Accepted | 2026-12-19 |
| [1628](1628-mp3-encoder.md) | An MPEG-1 Layer III encoder (`std.audio.mp3`): constant bit rate, joint stereo, gapless tag, on all cores; noise-to-mask at or below LAME's on the test songs *(delegated)* | Accepted | 2026-12-19 |
| [1650](1650-task-whole-rounds.md) | `task.whole_rounds(n)`: the task count nearest `n` that the pool runs in whole rounds of equal chunks (conc.par.29) *(delegated)* | Accepted | 2026-12-19 |
| [1588](1588-explain-entry-budget.md) | `ail explain` prints a plain example only while the entry stays within 450 characters (explain.cover.4 mean stays under 400; amends ADR 0336 and ADR 1314) *(delegated)* | Accepted | 2026-12-17 |
| [1585](1585-rows-q3k-sb.md) | `ys.rows_q3_k_sb(...)`: Q3_K rows with one activation scale a super-block, folded in double, the same bits everywhere (type.bytes.81) *(delegated)* | Accepted | 2026-12-13 |
| [1586](1586-rows-q8-raw-planes.md) | One-token `ys.rows_q8_0(...)` takes the three raw digit planes (`3 * 32 * nb` bytes, `cx` empty) in one fused kernel, the bits of the three-lane form (type.bytes.33) *(delegated)* | Accepted | 2026-12-13 |
| [1579](1579-free-dead-temporary-strings.md) | Proven-dead temporary strings go back to the free list after their last use, when at least 1 MB is live (native.scopefree.1) *(delegated)* | Accepted | 2026-12-16 |
| [1592](1592-list-f32-four-bytes.md) | Native `List[f32]` holds four bytes per element: loads widen, stores narrow, word-reading operations read a widened copy (#2644) *(delegated)* | Accepted | 2026-12-13 |
| [1602](1602-delta-rule.md) | `s.delta_rule(at, n, d, k, q, g, k2, ou)`: a gated delta rule's sweep over rows of singles with the outputs in registers, the loop's bits (type.coll.40) *(delegated)* | Accepted | 2026-12-18 |
| [1593](1593-f32-list-lanes.md) | Loops over `List[f32]` in lanes: single-precision lanes when every operation is an `f32` one, else doubles loaded widened and stored narrowed (native.vec.14, #2644) *(delegated)* | Accepted | 2026-12-13 |
| [1607](1607-pool-groups.md) | `task.groups()`: the pool's threads in runs of one core class and last-level cache, counts in thread order; Windows binds them in that order (conc.par.31) *(delegated)* | Accepted | 2026-12-19 |
| [1622](1622-std-audio-sound-toolkit.md) | `std.audio` sound toolkit: FFT and STFT, limiter, loudness, resampler, pitch (std.audio.16-22) *(delegated)* | Accepted | 2026-12-19 |
| [1624](1624-std-h264-mp4-aac-writers.md) | `std.video.h264`, `std.media.mp4`, `std.audio.aac`: H.264 High + AAC-LC MP4 writing in AIL *(delegated)* | Accepted | 2026-12-19 |
| [1625](1625-std-app-pick-types.md) | `std.app` file chooser limited to file types: `Picker.types` (std.app.22) *(delegated)* | Accepted | 2026-12-19 |
| [1626](1626-std-jpeg-encode.md) | `jpeg.encode`: baseline 4:2:0 JPEG with the Annex K tables scaled by quality (std.jpeg.8) *(delegated)* | Accepted | 2026-12-19 |
| [1627](1627-std-font-outlines.md) | `std.font`: TrueType outlines, text masks, strokes and painting *(delegated)* | Accepted | 2026-12-19 |
| [1629](1629-std-app-cursor-and-tooltip.md) | `std.app`: `Cursor` (pointer shape) and `Tip` (tooltip) ops over canvas rectangles (std.app.41-42) *(delegated)* | Accepted | 2026-12-19 |
| [1630](1630-std-app-font-features.md) | `std.app`: `StrFeatures` and `Measure.features`, CSS `font-feature-settings` on a text run (std.app.43) *(delegated)* | Accepted | 2026-12-19 |
| [1631](1631-std-app-input-methods.md) | `std.app`: `Caret` op makes a canvas a text field; input methods commit `key` events per grapheme and report composition as `compose` (std.app.44) *(delegated)* | Accepted | 2026-12-19 |
| [1632](1632-std-proc-by-pid.md) | `std.proc`: `terminate`, `kill_pid`, `alive` and `memory` of a process by its id (std.proc.18-21) *(delegated)* | Accepted | 2026-12-19 |
| [1633](1633-std-stats-signal-helpers.md) | `std.stats`: `interp`, `gradient`, `argmax`, `nanmedian` (std.stats.13-16) *(delegated)* | Accepted | 2026-12-19 |
| [1634](1634-fs-write-atomic.md) | `fs.write_atomic`: replace a file through a temporary file and a rename (`std.fs.57`) *(delegated)* | Accepted | 2026-12-19 |
| [1635](1635-json-with-opt-strs.md) | `Json.with_opt` (leave out a missing optional) and `Json.strs` (`json.query.7`) *(delegated)* | Accepted | 2026-12-19 |
| [1636](1636-rows-fold-in-singles.md) | `rows_q8_0_s`, `rows_q4_0_s`, `rows_q5_0_s`, `rows_mxfp4_s`, `rows_iq4_nl_s`: one plane with the fold in singles, `acc = fma(d, fma(sx, v, cx), acc)`, x86-64 and ARM64 kernels (type.bytes.98) *(delegated)* | Accepted | 2026-12-18 |
| [1638](1638-std-safetensors.md) | `std.safetensors`: the weight file read in place, header checked against shape and dtype, `floats` widens F64/F32/F16/BF16 (std.safetensors.1-6) *(delegated)* | Accepted | 2026-12-19 |
| [1639](1639-std-gpu-dit.md) | `std.gpu.dit`: adaptive layer norm, per-head RMS norm with rotation, gated residual, SwiGLU, column copies and half packing for diffusion transformers; non-causal attention through `attn_flash_mx` (std.gpu.66) *(delegated)* | Accepted | 2026-12-19 |
| [1643](1643-env-executable.md) | `env.executable()`: the full path of the running program, so it can start itself (std.env.9) *(delegated)* | Accepted | 2026-12-19 |
| [1644](1644-std-app-launcher-mode.md) | `std.app` launcher mode: a bundle's executable is the macOS host, which starts the program through a relay; `open` events carry files Finder opens (std.app.46) *(delegated)* | Accepted | 2026-12-19 |
| [1647](1647-audio-pitch-stretch.md) | `std.audio.pitch.stretch`: a sound made exactly N frames long with its pitch kept, by WSOLA (FFmpeg `atempo`) (std.audio.39) *(delegated)* | Accepted | 2026-12-19 |
| [1637](1637-std-kit-widget-kit.md) | `std.kit`: a widget kit drawn on `std.app` canvases, in thirteen modules (std.kit.1-12) *(delegated)* | Accepted | 2026-12-19 |
| [1640](1640-proc-memory-limit.md) | `RunOptions.memory_limit`: a child past it is asked to end, ended after 5 s, and the call fails `over_memory` (std.proc.22) *(delegated)* | Accepted, amended by [1694](1694-memory-limit-windows-job.md) | 2026-12-19 |
| [1641](1641-world-pitch-trackers.md) | `std.audio.pitch`: WORLD's DIO and StoneMask pitch trackers, results equal to WORLD's to rounding (std.audio.35-36) *(delegated)* | Accepted | 2026-12-19 |
| [1660](1660-mm32-panels.md) | `out.mm32_panels(...)`: heads times weight rows packed in panels of sixteen, one in-order fused chain in `f32` a number, register-blocked x86-64 and ARM64 kernels (type.bytes.100) *(delegated)* | Accepted | 2026-12-19 |
| [1668](1668-par-over-any-list.md) | A written `par for` runs on the pool over any list: lists of lists, unnamed lists, fields; `List[T]()` in the body; `font.paint_into` (conc.par.8, conc.par.13) *(delegated)* | Accepted | 2026-12-22 |
| [1674](1674-lane-variable-shifts-narrow-permute-casts.md) | Lane shifts by a variable count and `mulhrs` as vector code; saturating narrows, `permute64`, `pick128` and `as_*` casts (std.lane.4, 15, 16, 20, 21) *(delegated)* | Accepted | 2026-12-22 |
| [1642](1642-std-app-notify.md) | `std.app` notifications: `app.notify`, `app.notify_ask` lines and `start`'s `notify` flag (std.app.45) *(delegated)* | Accepted | 2026-12-19 |
| [1645](1645-mp3-decoder.md) | An MP3 decoder in `std.audio.mp3` (MPEG-1/2/2.5 Layer III, gapless as FFmpeg, filterbanks on all cores); matches FFmpeg's float decoder to 1e-6 (std.audio.37) *(delegated)* | Accepted | 2026-12-19 |
| [1646](1646-aac-decoder-mp4-reader-tags.md) | An AAC-LC decoder (`aac.decode_m4a`, `decode_adts`), an MP4 reader (`mp4.read`) and `std.audio.tags` (ID3, iTunes items); matches FFmpeg's decoder to 3e-7 (std.audio.38) *(delegated)* | Accepted | 2026-12-19 |
| [1653](1653-frames-start-zeroed.md) | Native stack frames start zeroed, so the conservative stack scan does not keep a returned call's garbage (`mem.gc.12`) *(delegated)* | Accepted | 2026-12-19 |
| [1656](1656-mm32-pack.md) | `mm32_pack` and `mm32_panels_packed`: `mm32_panels` with heads packed once for several ranges of rows; same bits (type.bytes.100) *(delegated)* | Accepted | 2026-12-20 |
| [1664](1664-child-on-a-terminal.md) | `proc.start_pty` starts a child on a terminal of its own (pty, ConPTY) and `proc.resize` changes its size; the output comes in pieces, not lines (std.proc.23-26) *(delegated)* | Accepted | 2026-12-21 |
| [1689](1689-std-gfx-2d-drawing.md) | `std.gfx` 2-D game drawing: polygons, circles, sprites, alpha, clip and camera, CPU-drawn by the GPU's coverage rule (std.gfx.12-16) *(delegated)* | Accepted | 2026-12-22 |
| [1694](1694-memory-limit-windows-job.md) | On Windows a memory limit measures and ends the child's whole job, since a shell's `exec` starts a second process (amends 1640, std.proc.22) *(delegated)* | Accepted | 2026-12-22 |
| [1705](1705-gpu-start-on-every-core.md) | `Device.translate` translates kernels on every core, and a large upload reads a mapped file ahead unless a slow disk has yet to give it (std.gpu.4, std.gpu.54) *(delegated)* | Accepted | 2026-12-23 |
| [1695](1695-ogg-aiff-alac-readers.md) | Readers for Ogg (Vorbis, Opus, FLAC), AIFF and Apple Lossless files (std.audio.42-44) *(delegated)* | Accepted | 2026-12-22 |
| [1698](1698-io-flush.md) | `io.flush()`, and buffered standard output written out before a sleep, a child, the network or standard input is waited for (std.io.10-11) *(delegated)* | Accepted | 2026-12-22 |
| [1658](1658-mac-gate-short-by-default.md) | `mac-gate.sh` runs the short final list by default on macOS (`--full` for a tag); `--changed` runs everything only for gate files that could hide a failure, and on the Mac never more than the final list; the Mac limits are the defaults *(designer)* | Accepted | 2026-12-22 |
| [1665](1665-std-app-menu-bar-and-file-drop.md) | `std.app`: a native menu bar with shortcuts (`App.menu_bar`, std.app.50) and files dropped on the window as `open` events (`App.drops`, std.app.51), both reachable through attach input *(delegated)* | Accepted | 2026-12-22 |
| [1690](1690-std-app-tick.md) | `std.app`: `App.tick_ms` gives timed `tick` events with the seconds since the last one, from the wait in `run` and not a task (std.app.52) *(delegated)* | Accepted | 2026-12-22 |
| [1691](1691-ail-package.md) | `ail package`: a macOS `.app`, a Windows zip or a Linux tarball with the hosts, icon and files, from one `app` line in `ail.pkg`; signing opt-in from the user's own keychain (tool.package.1-7, mod.pkg.14) *(delegated)* | Accepted | 2026-12-22 |
| [1662](1662-quiet-calls-in-loops.md) | `exp`, `tanh`, `ln`, `max` and `min` of floats are not calls to the passes that move reads out of a loop, so a loop that reads its lists through a `ref` and calls `exp` runs on lanes (native.fwd.4) *(delegated)* | Accepted | 2026-12-22 |
| [1669](1669-positioned-file-io.md) | File reads and writes at an offset are one positioned call on all three systems (std.fs.47) *(delegated)* | Accepted | 2026-12-22 |
| [1670](1670-audio-output-delay.md) | `StreamStatus.delay`, the output's own delay in frames; `played` is what has been heard on every host (std.audio.41) *(delegated)* | Accepted | 2026-12-22 |
| [1673](1673-formatter-fills-number-lists.md) | `ail fmt` fills a list of number literals to the line width instead of one number per line (fmt.fill, amends ADR 0169) *(delegated)* | Accepted | 2026-12-22 |
| [1688](1688-gpu-window-and-q8-mlx-product.md) | A window for `attn_flash_mx` (`FlashMx.win`) and Q8_0 weights in the MLX-shaped product (`GemmX.fmt`, `gemm_x_job_q8`) (std.gpu.55) *(delegated)* | Accepted | 2026-12-22 |
| [1682](1682-std-gpu-dense.md) | `std.gpu.dense`: products over f16 and bf16 weights with f32 sums, an erf GELU, and one head's attention weights read back (std.gpu.68) *(delegated)* | Accepted | 2026-12-22 |
| [1687](1687-std-gpu-conv-2d.md) | `std.gpu.conv`: a 2-D product (`open2`, `Shape2`) with strides, padding and dilation on both sides, transposed convolutions, f16 weights (std.gpu.69) *(delegated)* | Accepted | 2026-12-22 |
| [1659](1659-socket-slots-reused.md) | A closed socket's table slot goes to the next socket; its handle carries a reuse count, so a stale handle stays `closed` (std.net.12) *(delegated)* | Accepted | 2026-12-22 |
| [1683](1683-attend-full-f32.md) | `attend_full_f32`: full attention over `f32` keys and values, sixteen queries at a time through the `mm32_panels` kernel, one softmax a row (type.bytes.102) *(delegated)* | Accepted | 2026-12-22 |
| [1667](1667-signals-do-not-hold-a-select.md) | An open signal channel doesn't keep a select waiting once its other channels are closed, and a select sees every channel fed from outside (conc.select.1, conc.select.5) *(delegated)* | Accepted | 2026-12-21 |
| [1672](1672-crypto-aead-key.md) | `crypto.aead_key(suite, key)`: an AES key expanded once for `aead_seal`, `aead_open` and `hp_mask` (std.crypto.15) *(delegated)* | Accepted | 2026-12-21 |
| [1692](1692-std-gfx3d.md) | `std.gfx3d`: real 3D rendering: scenes as values, Metal pipeline and CPU rasteriser in AIL, a 3D view in a `std.app` window presented without copies (std.gfx3d.1-9) *(delegated)* | Accepted | 2026-12-22 |
| [1666](1666-app-event-kinds-grow.md) | `app.EventKind` may gain variants: `_` never warns on it, a `match` without `_` does, with a fix (std.app.53, expr.match.3) *(delegated)* | Accepted | 2026-12-22 |
| [1671](1671-enum-variant-parameter-defaults.md) | A variant without fields, `Enum.Variant`, can be a parameter default, as it can a field's (expr.call.4) *(delegated)* | Accepted | 2026-12-22 |
| [1675](1675-std-gpu-conv.md) | `std.gpu.conv`: strided, dilated and transposed 1-D convolutions as one product over windows, with snake, bias and residual in the kernel (std.gpu.67) *(delegated)* | Accepted | 2026-12-22 |
| [1676](1676-std-bpe.md) | `std.bpe`: byte-level BPE tokenizers with the GPT-2, Qwen2 and Llama 3 split patterns (std.bpe.1-6) *(delegated)* | Accepted | 2026-12-19 |
| [1677](1677-gpu-token-model-options.md) | Model options of `std.gpu.token`: head norms, GeGLU, post norms, soft cap, window, residual scale, LayerNorm, parallel blocks, ALiBi (std.gpu.62-65) *(delegated)* | Accepted | 2026-12-08 |
| [1678](1678-gpu-flash-decoding-attention.md) | Flash-decoding attention for the GPU decode step on Metal, `STEP_DEC` (std.gpu.50) *(delegated)* | Accepted | 2026-12-12 |
| [1679](1679-bytes-concat.md) | `bytes.concat(parts)`: a `List[bytes]` joined with one copy of each part (type.bytes.13) *(delegated)* | Accepted | 2026-12-19 |
| [1680](1680-rows-runs-of-sixteen.md) | `rows_*` calls of more than 16 tokens in runs of 16, a super-block decoded once for up to 8 runs, same bits (type.bytes.33) *(delegated)* | Accepted | 2026-12-19 |
| [1681](1681-std-net-dns.md) | `std.net.dns`: DNS queries, dynamic updates and TSIG for ACME DNS-01 (dns.1-8) *(delegated)* | Accepted | 2026-12-05 |
| [1686](1686-heap-goal-free-memory-macos-windows.md) | macOS and Windows: a heap goal above 256 MiB is held to the memory the system has free, as on Linux (mem.gc.5) *(delegated)* | Accepted | 2026-12-22 |
| [1693](1693-list-end-holds-no-stale-pointers.md) | When a list of pointers grows, the unused end of its new block is cleared, so a block scanned whole keeps no dead data alive (mem.gc.2) *(delegated)* | Accepted | 2026-12-22 |
| [1697](1697-large-builds-hold-twice-live.md) | The compiler's heap goal is at most 1 GiB, or twice the live bytes where that is more, so a large build does not peak at six times its live data (amends 1226, mem.gc.5) *(delegated)* | Accepted | 2026-12-22 |
| [1684](1684-index-offset-computed-in-guard.md) | `xs[2 * n + i]`: a part of an index that is fixed in the loop is computed once in the loop's guard, so the access loses its check and the loop can run in lanes (native.bce.16) *(delegated)* | Accepted | 2026-12-22 |
| [1685](1685-perf-explain-why-a-loop-stayed-scalar.md) | `ail perf --explain` gives the first thing that kept a loop out of the vector lanes, and finds loops with no bounds check left (tool.perf.1) *(delegated)* | Accepted | 2026-12-22 |
| [1661](1661-cuda-argument-blocks.md) | On CUDA every `std.gpu` kernel reads its arguments from a block in device memory, so runs of the quant and decode kernels replay as graphs too; 32 graphs kept; copies go through page-locked memory without waiting for the device (std.gpu.58) *(delegated)* | Accepted | 2026-12-22 |
| [1696](1696-gc-reserve.md) | `gc.reserve(mb)`: free heap pages in memory before the program needs them, touched by every task that makes the call, and kept by later collections (mem.gc.13) *(delegated)* | Accepted | 2026-12-22 |
| [1699](1699-par-reads-captured-collections.md) | A written `par for` may call read-only methods (`get`, `sum`, `slice`, `is_empty`) on a captured collection and name a field `self.f` or `f`, and stay on the pool; `ail check` no longer warns about a field (conc.par.8, conc.par.13) *(delegated)* | Accepted | 2026-12-22 |
| [1708](1708-rows-512-bit-lanes.md) | Prompt rows of Q4_K, Q5_K, Q6_K, IQ4_XS, Q8_0 and Q4_0 run in 512-bit registers on x86-64 CPUs with AVX-512 and VNNI, eight rows and 16 tokens at a time, the same bits; `AIL_ZMM=0` turns it off *(delegated)* | Accepted | 2026-12-23 |
| [1716](1716-early-exit-loops-in-vector-passes.md) | Search and compare loops (find a value, match length, first difference) run in vector passes of 32 bytes after three scalar turns; the loop as written takes the exit, and no read leaves the list (native.vec.15) *(delegated)* | Accepted | 2026-12-23 |
| [1700](1700-std-app-event-backlog.md) | `std.app.run` handles waiting events before it builds the view (at least every 16 ms) and joins runs of `move` and `scroll` events (std.app.54) *(delegated)* | Accepted | 2026-12-23 |
| [1701](1701-rows-q4k-odd.md) | `ys.rows_q4_k_odd(...)`: Q4_K rows whose minimum is exactly 7.5 times the scale (IQ3_S weights in 144 bytes a super-block), the bits of `rows_q6_k_sb` (type.bytes.104) *(delegated)* | Accepted | 2026-12-23 |
| [1702](1702-std-net-sntp.md) | `std.net.sntp`: the time from a time server, with a median of several (sntp.1-4) *(delegated)* | Accepted | 2026-12-23 |
| [1706](1706-decoders-bound-hostile-input.md) | The std decoders bound what a hostile file can cost: JPEG scans, VP9 and AV1 frame sizes, glTF nodes, GIF frames, zip entries (std.jpeg.1, std.vpx.2, std.avif.10, std.gfx3d.16, std.gif.3, std.compress.5) *(delegated)* | Accepted | 2026-12-22 |
| [1703](1703-short-divide-x86.md) | x86-64 divides in 32 bits when both operands are in 0 .. 2^32 - 1, with no test where the value ranges prove it (native.div.1) *(delegated)* | Accepted | 2026-12-23 |
| [1709](1709-gfx3d-shader-functions.md) | `std.gfx3d` shaders are ordinary AIL functions that the compiler turns into Metal and SPIR-V; no new syntax (std.gfx3d.41) *(delegated)* | Accepted | 2026-12-23 |
| [1717](1717-rows-intel-amx.md) | Prompt rows of Q8_0, Q4_0, the K-quants from Q4_K up and IQ4_XS run on Intel AMX's tiles on Linux, 16 rows and 16 tokens at a time, the same bits; `AIL_AMX=0` turns it off *(delegated)* | Accepted | 2026-12-23 |
| [1710](1710-wide-rows-q3k-moe-half.md) | Prompt rows of Q3_K, MXFP4 and IQ4_NL run in 512-bit registers and on Intel AMX, and the products of F16, BF16 and F32 weights in 512-bit registers, the same bits *(delegated)* | Accepted | 2026-12-23 |
| [1772](1772-attention-512-bit-registers.md) | `attend_f16`, `attend_q8_0`, `attend_f32`, `attend_f16_t` and the `_ml` forms run in 512-bit registers on x86-64 CPUs with AVX-512, the same bits; `AIL_ZMM=0` turns it off *(delegated)* | Accepted | 2026-12-23 |
| [1712](1712-gfx3d-shadow-steps.md) | `Light.shadow_steps`: up to four squares around the eye share the one shadow map, each a third the reach of the next, with a per-square depth range and a texel-sized bias (std.gfx3d.43) *(delegated)* | Accepted | 2026-12-23 |
| [1713](1713-gfx3d-ambient-occlusion.md) | `Scene.occlusion`: ambient occlusion from the frame's depth alone, 16 turned places and a 4 by 4 mean, the same arithmetic on the CPU, Vulkan and Metal; the GPUs take a pixel's middle depth from its four samples (std.gfx3d.45) *(delegated)* | Accepted | 2026-12-23 |
| [1714](1714-gfx3d-bloom.md) | `Scene.bloom`: a glow from what is above a threshold in the tone-mapped frame, through a picture an eighth the size blurred with 25 weights, the same arithmetic on the CPU, Vulkan and Metal; the Vulkan frame's render pass is made of parts (std.gfx3d.46) *(delegated)* | Accepted | 2026-12-23 |
| [1715](1715-gfx3d-cutout-coverage.md) | On the GPUs a solid cut-out's edge is smoothed: the shader writes the share of the pixel inside the edge and the pipeline turns it into samples; the CPU, see-through cut-outs and the shadow map keep the plain test (std.gfx3d.47) *(delegated)* | Accepted | 2026-12-23 |
| [1719](1719-gfx3d-sky-mirror-wetness.md) | `Light.mirror`: shiny surfaces mirror the sky's two colors by shine, more at a flat angle; `Scene.wetness`: what faces up gets darker, shinier and glossier; a cube map is deferred to ADR 1720 (std.gfx3d.48, .49) *(delegated)* | Accepted | 2026-12-23 |
| [1720](1720-gfx3d-environment.md) | `renderer.add_environment` keeps six square pictures as surroundings; `Scene.environment` makes shiny surfaces mirror them in place of the sky's two colors, a duller surface a smaller copy; one more binding of the frame's set on Vulkan (std.gfx3d.50) *(delegated)* | Accepted | 2026-12-23 |
| [1721](1721-gfx3d-overlay-in-step.md) | `view.overlay_first`: on the window route `show` asks the host to draw the frame's ops first (`gpuask` with a number the ops carry) and the program calls `show` again when `overlay_ready()`; without it the ops there are a frame late (std.gfx3d.54) *(delegated)* | Accepted | 2026-12-23 |
| [1722](1722-gfx3d-light-through.md) | `Instance.through`: a light behind a surface adds that share of what it would from the front, shadowed, with no highlight, so leaves seen against the sun glow; carried in the record's number of maps in 256 steps (std.gfx3d.55) *(delegated)* | Accepted | 2026-12-23 |
| [1723](1723-gfx3d-sky.md) | `Scene.sky`: the surroundings drawn behind everything in place of the background color, graded as light and clear of fog; on GPUs one square item at depth 0.9999 that the lamps' shader fills from the cube (std.gfx3d.56) *(delegated)* | Accepted | 2026-12-23 |
| [1724](1724-gfx3d-scene-reflections.md) | Shiny things mirror the scene: `Renderer.capture` draws six pictures from a place for `add_environment`, `Scene.reflections` names them while `environment` stays the sky, `update_environment` replaces them (std.gfx3d.57) *(delegated)* | Accepted | 2026-12-23 |
| [1725](1725-gfx3d-lamp-shadows.md) | `Light.lamp_shadows`: the nearest lamps, at most 4, cast shadows through six small squares each in the last quarter of the shadow map; the sun keeps three quarters (std.gfx3d.58) *(delegated)* | Accepted | 2026-12-23 |
| [1729](1729-gfx3d-halos.md) | `PointLight.halo`: the air around a lamp glows, summed along each line of sight as far as the surface in closed form, so walls hide it; over the background the GPUs draw the sky's square in the background color (std.gfx3d.59) *(delegated)* | Accepted | 2026-12-23 |
| [1730](1730-gfx3d-bounced-light.md) | `Light.bounce`: surfaces gain the blurriest copy of the mirrored surroundings towards their normal as ambient light, one cube lookup when on; with `Renderer.capture` the scene's own light comes back (std.gfx3d.60) *(delegated)* | Accepted | 2026-12-23 |
| [1731](1731-gfx3d-contact-shade.md) | `Occlusion.contact`: a second ring of ambient occlusion at a quarter of the radius, added in the same pass, seats things on the ground; a branch in the shader, so free when 0 (std.gfx3d.61) *(delegated)* | Accepted | 2026-12-23 |
| [1732](1732-gfx3d-shafts-of-light.md) | `Light.shafts`: the air shows the sun where the shadow map says it reaches, 12 single-texel lookups along the sight line of each texel of a quarter-size picture with 16 ordered starts, spread over 5 by 5 texels by distance and added after the solid items (std.gfx3d.62) *(delegated)* | Accepted | 2026-12-23 |
| [1737](1737-gfx3d-upscale.md) | `Viewport.set_upscale`: a view's scene drawn with 1 to 4 times fewer pixels each way and enlarged, by MetalFX's spatial scaler on macOS 13 and later (loaded at run time) and by the host's stretching elsewhere; the canvas's ops stay sharp (std.gfx3d.65) *(delegated)* | Accepted | 2026-12-23 |
| [1733](1733-gfx3d-prepare-ahead.md) | `Renderer.prepare(scene, w, h)` makes a frame's target, passes and shaders ahead; unprepared, a new set of effects draws with the full shader while its own is made one pipeline a frame (std.gfx3d.63) *(delegated)* |
| [1738](1738-gfx3d-texture-patches.md) | `Instance.patches`: a texture also shades its surface in patches 8 times its size, by the same picture read larger over its smallest copy, so repeated ground varies and keeps detail far away (std.gfx3d.66) *(delegated)* |
| [1739](1739-gfx3d-crown.md) | `gfx3d.crown`: a tree's crown as one mesh of leaf cards whose normals all point out from its middle, so it is lit as one round body (std.gfx3d.67) *(delegated)* |
| [1740](1740-gfx3d-veils.md) | `Instance.veil` and `Scene.veils`: an item drawn soft and see-through by its alpha times its texture's, both sides, with fades where it meets a surface, near the eye and far away, or added, reading the frame's depths (std.gfx3d.68) *(delegated)* |
| [1741](1741-gfx3d-water.md) | Water is a veil: `Veil.deep` hides what is behind by its depth and wholly at a glance along the surface, `waves`, `span` and `speed` ripple the normal by four fixed sines over the world, moving with `Scene.time` (std.gfx3d.69) *(delegated)* |
| [1745](1745-gfx3d-smoothing.md) | `Scene.smoothing`: each frame keeps a share of the one before, found again by depth and the two cameras, held between its neighbours, and only where the frame before showed the same surface; the view shaken by part of a pixel a frame (`shake`) so a still view is smoothed too; no trails, a sliding pattern smears while it moves (std.gfx3d.70) *(delegated)* |
| [1750](1750-gfx3d-half-occlusion.md) | `Occlusion.half`: the shade worked out for every second pixel each way and spread by how well distances fit, about a third of the work, for integrated GPUs (std.gfx3d.71) *(delegated)* |
| [1746](1746-gfx3d-worked-out-sky.md) | `gfx3d.sky_faces(Sky)`: the surroundings worked out from the sun, the air, the haze and a layer of clouds, as six pictures, with no renderer change (std.gfx3d.72) *(delegated)* |
| [1751](1751-gfx3d-colour-grading.md) | `Scene.look`: tint, saturation, contrast and darker corners over the finished frame in one pass (std.gfx3d.76) *(delegated)* |
| [1753](1753-gfx3d-light-laid-over.md) | Halos, shafts and bloom are laid over the frame (`d + (1 - d) * a`), so light on light never clips to white (std.gfx3d.46, .59, .62) *(delegated)* |
| [1755](1755-gfx3d-contact-shade-solid.md) | The contact shade counts what is seen as solid for `radius` behind, so it reaches the foot of what casts it; one place's part is bounded (std.gfx3d.61, amends 1731) *(delegated)* |
| [1756](1756-gfx3d-standing-water-gloss.md) | Soaked ground that faces up has a gloss of up to 512 (`WET_POOL`), by the fourth power of how wet: the sun is a glint, not a sheet (std.gfx3d.49, amends 1719) *(delegated)* |
| [1757](1757-gfx3d-mirror-far-side.md) | The mirrored sky's share goes by the size of `n.v`, whatever its sign: a normal that faces away, as on a crown's far cards, is its other side (std.gfx3d.48, amends 1719) *(delegated)* |
| [1758](1758-gfx3d-depth-of-field.md) | `Scene.focus`: one whole-frame pass blurs what lies behind a distance, each tap counted by its own share so nothing sharp bleeds into the blur; off by default at no cost (std.gfx3d.79) *(delegated)* |
| [1759](1759-gfx3d-motion-blur.md) | `Scene.motion`: one whole-frame pass streaks what the camera's own move carries across the frame, from the camera matrix of the frame before and the depths; items do not grow, a still view has no pass (std.gfx3d.80) *(delegated)* |
| [1789](1789-kept-lists-compared-word-for-word.md) | Under `--accel` a list kept on the device is used again only after every word has been compared with the kept copy; the sums of its words only remember a list seen once (std.gpu.6) *(delegated)* |
| [1747](1747-gfx3d-eye-adapting.md) | `Grade.adapt`: the exposure follows 256 measured pixels of each finished frame, by the same steps on the CPU, Vulkan and Metal (std.gfx3d.77) *(delegated)* |
| [1704](1704-json-view-read-only-reader.md) | `JsonView`: an experimental read-only JSON reader beside `Json`, for large documents read once (json.view.1-5) *(delegated)* | Accepted | 2026-12-23 |
| [1763](1763-fs-hold-evict.md) | `fs.hold(view, at, n)` keeps pages of a view in memory where `fs.lock` is refused too, and `fs.evict` takes pages out of the file cache at once (std.fs.59); `os.memory_available()` is the memory free to use (std.os.10) *(delegated)* | Accepted | 2026-12-23 |
| [1773](1773-gguf-formats-mlx-shaped-prefill.md) | Every GGUF format of the prefill in the MLX-shaped product (`GemmX.fmt`, `gemm_x_job_k`) (std.gpu.55) *(delegated)* | Accepted | 2026-12-23 |
| [1707](1707-task-worker.md) | `task.worker()`: the pool thread a task runs on, to keep apart what every task writes (conc.par.32) *(delegated)* | Accepted | 2026-12-23 |
| [1711](1711-mac-audio-host-in-ail.md) | The macOS audio host is written in AIL over Audio Queues, speaking the Swift host's lines; Swift stays the default until the AIL one matches it on a Mac *(delegated)* | Accepted | 2026-12-23 |
| [1718](1718-list-copies-without-a-list-object.md) | Native: a list copied into a struct field kept in place is copied without a list object of its own; a run-time census of what cannot leave its function (native.sroa.4) *(delegated)* | Accepted | 2026-12-23 |
| [1726](1726-fields-inside-fields-through-the-owner.md) | Native: a field inside a field is read through the struct that holds it, so structs of structs lose their objects or live in the caller's frame as structs of numbers do (native.sroa.5) *(delegated)* | Accepted | 2026-12-23 |
| [1727](1727-tuple-results-and-joined-objects-in-the-frame.md) | Native: a tuple result is built in the caller's frame with the structs it holds, and structs picked in a branch live in the frame when only read or lent (native.stack.7, native.stack.8) *(delegated)* | Accepted | 2026-12-23 |
| [1742](1742-std-gpu-dense-packed.md) | `std.gpu.dense`: a product over weights packed once for Metal, one SIMD group a threadgroup and no shared tile memory (std.gpu.71) *(delegated)* | Accepted | 2026-12-23 |
| [1734](1734-pointer-free-objects-in-leaf-pages.md) | Struct and tuple objects with no reference field are allocated in the leaf pages the collector never reads, and an empty list is marked without being scanned (mem.gc.7); the trigger for large allocations stays as it is *(delegated)* | Accepted | 2026-12-23 |
| [1736](1736-gfx3d-load-limit.md) | `renderer.set_load_limit(ms)`: new meshes reach the GPU in pieces within a time a frame, drawn once whole; `ready` and `loading` (std.gfx3d.73) *(delegated)* | Accepted | 2026-12-23 |
| [1749](1749-type-parameters-clash-in-their-own-module.md) | A type parameter clashes only with names its own module can use, so a program's `struct K` compiles (gen.decl.2) *(delegated)* | Accepted | 2026-12-23 |
| [1744](1744-hidden-copy-report.md) | Hidden copies are reported, not written: `ail perf --explain` lists a function's copies and `ail build --copies FILE` every copy of a program, one line each with the loop and how to avoid it (tool.perf.7, tool.perf.8) *(delegated)* | Accepted | 2026-12-24 |
| [1760](1760-own-method-past-a-trait.md) | `Type.name(x)` calls a type's own method when a trait's has the name too (trait.res.3) | Accepted | 2026-12-24 |
| [1761](1761-mark-helpers-for-one-thread.md) | Native: a program with one thread and a large heap gets up to three threads that help the collector mark; `AIL_GC_HELPERS=0` turns them off *(delegated)* | Accepted | 2026-12-24 |
| [1764](1764-low-pause-debt-follows-marking.md) | Native low-pause: a mark that begins with a quiet pool spreads its schedule over the whole room and an allocating thread owes only what the mark is behind it, so idle workers' marking lowers the debt *(delegated)* | Accepted | 2026-12-24 |
| [1752](1752-gfx3d-hidden-items.md) | `std.gfx3d`: an item in view that stands wholly behind solid boxes (`Mesh.solid`, per mesh) is not drawn; tested on the CPU against 256 by 144 cells of depth, never dropping what would show (std.gfx3d.78) *(delegated)* | Accepted | 2026-12-24 |
| [1754](1754-attend-q8-0-at-block-offsets.md) | `attend_q8_0_at` and `attend_q8_0_ml_at`: blocks of an 8-bit cache at offsets of their own, many to a piece of memory (type.bytes.65) *(delegated)* | Accepted | 2026-12-23 |
| [1762](1762-mark-helpers-sweep.md) | Native: a collection with mark helpers sweeps at once with them instead of lazily; collector changes for interactive programs are judged by the longest frame *(delegated)* | Accepted | 2026-12-24 |
| [1765](1765-low-pause-sweep-beside-the-program.md) | Native low-pause: after a quiet mark of a process with threads the stop ends with the marking, and an idle worker sweeps the heap afterwards in ranges it takes under the allocation lock and sweeps outside it; `AIL_GC_VERIFY=snapshot-poison` | Accepted |
| [1798](1798-fft-work-area-kept-between-transforms.md) | std.audio.fft: `work(p)`, `rfft_in` and `irfft_in` keep one work area between real transforms, so a block filter allocates nothing per block; `rfft_at` and `irfft_with` unchanged *(delegated)* |
| [1766](1766-list-literals-without-a-list-object.md) | Native: a list literal that fills a struct field kept in place is built without a list object of its own: its element block alone, the pushes as stores (native.sroa.6) *(delegated)* | Accepted | 2026-12-24 |
| [1767](1767-low-pause-quick-allocation-in-a-mark.md) | Native low-pause: during a mark with threads an ordinary block of at most 232 bytes comes from the thread's black cache by a short path (`gc_inc_quick`), about 165 instructions for 370; the debt is paid by the same allocations as before; the default collector is unchanged | Accepted |
| [1769](1769-mem-copy-list-to-pointer.md) | `mem.copy(dst *u8, src List[u8])` writes a list's bytes to a pointer in one copy: exactly its length, nothing for an empty list, checked against `std.mem` blocks (std.mem.2) *(delegated)* | Accepted | 2026-12-24 |
| [1770](1770-loop-reads-in-place-exact-walk.md) | A loop over a parameter's list: the walk that asks whether a type may hold a `ref` is exact with no depth limit; a channel, an atomic and a mutex given to a call still keep the loop's copy *(delegated)* | Accepted | 2026-12-24 |
| [1771](1771-ref-reach-exact.md) | Which values can hold a `ref`, exactly: tuples, type arguments, what a `Channel` carries and a `Mutex` holds, and function values that copied one; no depth limit (own.ref.2) *(delegated)* | Accepted | 2026-12-24 |
| [1774](1774-collector-does-not-wait-for-idle-helpers.md) | Native: the collector does not wait for a mark helper that holds no work, and watches working helpers instead of yielding; using fewer helpers on a busy machine was measured and dropped *(delegated)* | Accepted | 2026-12-25 |
| [1776](1776-generic-type-that-grows-itself.md) | A generic type that uses itself with a larger type argument on every round is an error at its declaration, and such a function when the program is built; before, the build never ended (gen.decl.3) *(delegated)* | Accepted | 2026-12-25 |
| [1777](1777-gfx3d-materials.md) | `Instance.metal` and `Instance.rough` make an item a material: GGX highlight with Smith visibility and Schlick Fresnel from the sun and lamps, surroundings mirrored by a fit with no table, the record no larger, and no cost for a scene with none (std.gfx3d.81) *(delegated)* | Accepted | 2026-12-25 |
| [1778](1778-gfx3d-puddles.md) | `Scene.puddles` puts standing water in patches on wet, flat ground: a pattern of whole numbers fixed to the world that the three renderers work out to the same bits, tied to `wetness`, one more effect bit and no cost for a scene without it (std.gfx3d.82) *(delegated)* | Accepted | 2026-12-25 |
| [1779](1779-copy-notes-before-inlining.md) | The copy report takes each copy's line and purpose from notes the lowering leaves before calls are put inline, so copies made for a call's arguments are listed (tool.perf.7, tool.perf.8) *(delegated)* | Accepted | 2026-12-25 |
| [1780](1780-gfx3d-raindrop-rings.md) | `Puddles.rings` draws the rings raindrops make in puddles and on rippled water: one drop a square in two layers, placed by the puddles' whole-number hash and moved by `Scene.time`, faded by distance and angle, one more effect bit (std.gfx3d.83) *(delegated)* | Accepted | 2026-12-25 |
| [1781](1781-gfx3d-mirror-the-frame-before.md) | `Scene.mirror_frame` makes smooth, shiny surfaces mirror what the frame before showed: the mirrored line of sight is followed through that frame's depths in the main pass, twelve places and four halvings, with a thickness and fades, falling back to the sky, one more effect bit *(delegated)* | Accepted | 2026-12-25 |
| [1782](1782-gfx3d-rain-cover.md) | `Scene.rain_cover` keeps ground under a roof dry: what casts shadows is drawn into one more square of the shadow map from straight above, and a surface's wetness and puddles are multiplied by how open to the sky its place is there *(delegated)* | Accepted | 2026-12-25 |
| [1783](1783-gfx3d-cone-lamps.md) | A lamp with `PointLight.towards` is a cone of light: its light is multiplied by a share that is 1 within `inner` degrees of that way and 0 from `outer` on, from four floats a lamp that every renderer reads; shadows and halos stay as for a lamp that shines all round *(delegated)* | Accepted | 2026-12-25 |
| [1784](1784-own-struct-arguments.md) | A struct made for a call is handed to a function that keeps its own copy (MIR pass `owntake`) *(delegated)* | Accepted | 2026-12-25 |
| [1785](1785-gfx3d-many-lamps.md) | `Light.many_lamps` lets 256 lamps count: they are sorted into 64 by 64 cells over x and z when a lamp changes, and a surface looks only at the lamps whose reach touches the cell of its place, which gives the picture that looking at all of them gives *(delegated)* | Accepted | 2026-12-25 |
| [1786](1786-gfx3d-lamp-fog.md) | The halo of a lamp that casts shadows or is a cone is marched: its part of a sight line is cut into 8 pieces of equal angle around the lamp, each the exact share of that piece times one look into the lamp's shadow squares and the cone's share; other halos keep the formula *(delegated)* | Accepted | 2026-12-25 |
| [1787](1787-c-library-threads-for-programs-that-bind-c.md) | A Linux program that binds a C library starts its workers with `pthread_create` on the same stacks, so each has its own C-library state; a first call binds under a lock; other programs are lowered as before (`ffi.load.4`; amends ADRs 0599 and 0870) | Accepted |
| [1788](1788-gfx3d-cells-automatic.md) | The cells of many lamps are used whenever a scene has 4 lamps or more, since they give the same picture faster, also when lamps move; `Light.many_lamps` only raises the count from 32 to 256, and the block goes to the card in copies *(delegated)* | Accepted | 2026-12-25 |
| [1790](1790-counts-suite.md) | The gate suite `counts` and `ail build --counts`: parallel loops, vector loops and copies of 39 programs against a kept file, so a change that only makes programs slower is red (gate.counts.1-3) *(delegated)* | Accepted | 2026-12-25 |
| [1791](1791-gfx3d-prepared-reversed.md) | `gfx3d.prepared(mesh, reversed: true)`: the bytes also hold the triangles last to first, for a mesh drawn with a cut-off; off by default, 12 bytes a triangle (std.gfx3d.75) *(delegated)* | Accepted | 2026-12-25 |
| [1792](1792-gfx3d-occlusion-from-the-eye.md) | Ambient occlusion rebuilds places counted from the eye, not from the world's origin: far from the origin a GPU's 32-bit floats striped flat faces close to the camera; one matrix in `occlusion_block`, no shader changes *(delegated)* | Accepted | 2026-12-25 |
| [1775](1775-par-for-refuses-outside-refs.md) | A written `par for` may not write through a `ref` from outside the iteration: an error, not a promise; a cell made in the iteration, reads, and function values that write nothing stay allowed (conc.par.33) | Accepted | 2026-12-25 |
| [1793](1793-lists-taken-out-of-a-struct.md) | A list read out of a struct that a call has just made is taken, not copied, when nothing reads the field afterwards (MIR pass `ownfield`) *(delegated)* | Accepted | 2026-12-25 |
| [1794](1794-reserve-in-front-of-the-outer-loop.md) | Native: the room for a push loop inside a counted loop is asked for once, in front of the outer loop *(delegated)* | Accepted | 2026-12-25 |
| [1795](1795-bytes-reads-at-a-fixed-step.md) | Native: the bounds of `bytes` reads at `a + i * s`, with `a` and `s` fixed, are tested once in front of a counted loop (native.bce.21) *(delegated)* | Accepted | 2026-12-25 |
| [1796](1796-order-of-a-receiver-and-its-arguments.md) | Arguments are read in turn and keep their value when a later one changes the place; a built-in method that only reads its receiver reads it first, one that changes it and a program's own method reach it after the arguments (expr.call.3, own.val.1) *(delegated)* | Accepted | 2026-12-25 |
| [1768](1768-model-fuzz-against-python.md) | Random programs are compared with a model in Python that knows what each prints (fuzz.model.1-3, `tools/fuzz/model/`, gate suite `modelfuzz`: 40 programs from seed 1) *(delegated)* | Accepted | 2026-12-24 |
| [1871](1871-change-in-place-across-statements.md) | Native: a field taken out, changed and stored back is changed in place whatever stands in between, when that can't see the field or leave the block (a clock reading, a constant, `match`, `else` with a value); the copy report names the line that keeps a copy (tool.perf.7, tool.perf.8) *(delegated)* | Accepted | 2026-12-29 |
| [1872](1872-gc-log.md) | `AIL_GC_LOG=1`: one line on standard error after each stop of the collector, with the time each phase took *(delegated)* | Accepted | 2026-12-26 |
| [1873](1873-low-pause-quiet-pool-with-idle-workers.md) | Native low-pause: a mark that began with a busy pool becomes quiet once at most one worker is busy, and the sweep then runs beside the program; a quarter of idle workers is enough only while collections are far apart *(delegated)* | Accepted | 2026-12-26 |
| [1874](1874-gc-hint-starts-a-low-pause-mark.md) | In a low-pause build `gc.hint()` starts a collection beside the program and returns, and does nothing while one runs *(delegated)* | Accepted | 2026-12-26 |
| [1876](1876-stop-points-by-work.md) | A short loop whose turns hold loops or heavy calls gets a stop point for the collector once its work passes that of 4,096 small turns (amends 1384) *(delegated)* | Accepted | 2026-12-28 |
| [1877](1877-card-waits-count-as-parked.md) | A thread that waits for the graphics card in `std.gfx3d` or `std.gpu` counts as parked for the collector, so a stop does not wait for the card (amends mem.gc.2, ffi.cb.4) *(delegated)* | Accepted | 2026-12-28 |
| [1797](1797-lists-taken-out-of-a-struct-argument.md) | A struct argument made for one call hands its lists to the function that copies them out, in a second body `NAME$part<k>` (MIR pass `ownpart`) *(delegated)* | Accepted | 2026-12-25 |
| [1799](1799-tls13-server-secp256r1.md) | The TLS 1.3 server takes secp256r1 key exchange as well as X25519, X25519 first (std.net.47) *(delegated)* | Accepted | 2026-12-25 |
| [1800](1800-gfx3d-finishes.md) | `Scene.finishes`, `Instance.finish` and `finish_over`: a table of ways a material is lit close to the eye, masked by the red of the roughness map in three bands; `Camera.pixels_per_metre` and `Scene.quality` choose between a close and a far form (std.gfx3d.89) *(delegated)* | Accepted | 2026-12-26 |
| [1801](1801-gfx3d-contact-shadows.md) | `Light.contact` gives the sun contact shadows: a lit pixel walks that many world units towards the sun through the depths of the frame before, in the main pass, one place a pixel and closest at the start, with a thickness and a fade, only where that frame showed the place itself; one more effect bit *(delegated)* | Accepted | 2026-12-26 |
| [1802](1802-gfx3d-occlusion-by-horizons.md) | `Occlusion.horizon` finds ambient occlusion from horizons: two lines a pixel, four places each way, the cosine-weighted light between the two tops divided by its open value; in the pass that is there, as many reads as the ring, opt-in *(delegated)* | Accepted | 2026-12-26 |
| [1803](1803-std-chains.md) | `std.chains`: coats, capes, long hair and ropes as chains of points, numbers only, one `Chains` for a scene; fixed steps of 1/120 s, lengths before bodies, wearer's movement partly taken along; `gfx3d.pose_chains` writes the joints in a fixed order, `mix` and `Chains.fade` change levels with no jump; no new syntax *(delegated)* | Accepted | 2026-12-26 |
| [1804](1804-gfx3d-skin.md) | Skin: `Finish.scatter` wraps the light of the sun and the lamps past the edge of its shadow, a channel at a time, close to the eye only; the wrapped light is shadowed with the place moved towards the light by `Finish.thick` (std.gfx3d.92) *(delegated)* | Accepted | 2026-12-26 |
| [1805](1805-gfx3d-near-bounce.md) | What the picture shows lights what is near it (`Light.near_bounce`, std.gfx3d.93) *(delegated)* | Accepted | 2027-01-01 |
| [1806](1806-gfx3d-light-probes.md) | `std.gfx3d.probes`: boxes of probes that walls stop, traced on the CPU against the still items and read by the software renderer and both graphics backends; shown only once traced enough; off unless a scene names them *(delegated)* | Accepted | 2026-12-26 |
| [1807](1807-gfx3d-grass.md) | Grass in `std.gfx3d` is blades made in the vertex shader from whole-number hashes, `Scene.grass` on a `Ground`: no record a blade, one draw a square, fewer and wider blades far off, solid strips lit at their points; off by default | Accepted |
| [1808](1808-gfx3d-cheaper-shadow-map.md) | Each square of the sun's shadow map draws only the casters that lie over it seen along the light, ordered so a square draws the first records of each draw; `Instance.shadow_mesh` casts by another, solid mesh, and `Light.shadow_turns` draws the farther squares every other or third frame *(delegated)* | Accepted | 2026-12-26 |
| [1809](1809-gfx3d-gusts.md) | The wind's gusts are scene settings, `Scene.gusts` (speed, ripple, share), with `Scene.gust(p)` for whatever else the wind moves; the defaults are the numbers std.gfx3d.42 had, and a GPU gets them in the clock of an item's record | Accepted |
| [1810](1810-gfx3d-enlarging-and-sharpening.md) | Enlarging and sharpening on every renderer, ported from FSR 1 (MIT): `Look.sharpen`, `Renderer.set_upscale` and `render_enlarged`; a Vulkan window draws smaller and enlarges, overlay last (std.gfx3d.99) *(delegated)* |
| [1811](1811-gfx3d-tone-curves.md) | `Tone.AgX` and `Tone.Neutral` fit the three channels together, so strong colored light goes to white: AgX written from its idea with numbers worked out here, Khronos PBR Neutral ported (Apache 2.0); one effect bit, other tones as before to the bit (std.gfx3d.100) *(delegated)* | Accepted | 2026-12-26 |
| [1812](1812-gfx3d-dither.md) | `Grade.dither`, off by default: the surface shader adds up to half a level of interleaved gradient noise before the frame is cut to 8 bits, so slow changes of color show no bands; a fixed pattern, one effect bit (std.gfx3d.101) *(delegated)* | Accepted | 2026-12-26 |
| [1813](1813-gfx3d-cloth.md) | Cloth: `Finish.sheen` and `sheen_rough` add a sheen lobe (Estevez and Kulla's distribution, Neubelt's visibility) to the material's light for the sun and the lamps, close to the eye only (std.gfx3d.102) *(delegated)* | Accepted | 2026-12-26 |
| [1815](1815-gfx3d-detail.md) | `std.gfx3d.detail`: the level of each thing by its size on the screen (pixels a metre, zoom and quality in it), with margins, a few best places for the largest, fades, a calm shadow level and `reach` for far cells; a budget steers `Scene.quality` by the time between frames against a wanted pace, never by GPU ms; plain AIL the program asks, renderer unchanged *(delegated)* | Accepted | 2026-12-26 |
| [1816](1816-gfx3d-shows-and-fade.md) | `Instance.shows`: the sum of `SHOWS_EYE`, `SHOWS_SHADOW` and `SHOWS_MIRROR`, so an item can be for the shadow or a mirror alone and a shadow can keep its level; `casts` false still wins; `Instance.fade` leaves a fixed pattern of pixels out, so two levels cross over with nothing blended | Accepted | 2026-12-26 |
| [1836](1836-gfx3d-edge-on.md) | `Instance.edge_on`: a cut-out card seen under a given sine to the line of sight is left out, in the pixel, softly by a rising cut-off and by the triangle's own plane; shadows stay; no effect bit | Accepted | 2026-12-26 |
| [1817](1817-gfx3d-textures-in-blocks.md) | std.gfx3d textures in blocks: BC7 for color and BC5 for normal maps, packed and unpacked in AIL, read by the GPU as they are and unpacked where it cannot; `texture_bytes` keeps them in a file *(delegated)* | Accepted | 2026-12-26 |
| [1818](1818-gfx3d-item-shade-opt-out.md) | `Instance.shade: false` leaves an item out of the shade of the corners and the contact shadows: drawn with the solid items, then once more over its own pixels after the shade and before the light of the air; it still gives the shade (std.gfx3d.112) *(delegated)* |
| [1819](1819-gfx3d-soft-edges.md) | The soft edge of a cut-out, for hair: `Finish.fringe` draws the pixels the cutoff leaves out once more, blended by `alpha / cutoff` and writing no depth, close to the eye only; `spread_color` for the picture (std.gfx3d.113) *(delegated)* | Accepted | 2026-12-26 |
| [1820](1820-gfx3d-finish-not-material.md) | A finish makes no item a material (`finish_code` holds it with the shine too, in steps of 16); skin's wrap is a tail past the shadow's edge that leaves the lit side as it was, and the place asked of the shadow map is moved only where the surface faces away (amends 1800 and 1804; std.gfx3d.89, .92) *(delegated)* | Accepted | 2026-12-26 |
| [1821](1821-gfx3d-sway-per-vertex.md) | `Mesh.sway`, a height above its plant's foot for each vertex, so that plants merged into one mesh sway as plants drawn one by one; a GPU holds it in the color stream, at no memory |
| [1822](1822-gfx3d-ground-under-grass.md) | The ground under grass is changed by the lit shaders (`EXTRA_LAWN`): darker close by, the grass's mean colour from half the `reach` on and past it, by the cover's alpha, found through a grid; no shader on the item | Accepted |
| [1823](1823-gfx3d-rain.md) | Rain falling in the air is a scene setting, `Scene.rain`: up to 20,000 thin streaks out to 40 units made in the vertex shader, leaning by `Scene.rain_lean` (std.gfx3d.116) *(delegated)* | Accepted | 2026-12-26 |
| [1824](1824-gfx3d-two-sets-by-finish.md) | What wears no finish is drawn by the same set of pipelines without the finishes' code; draws are parted by whether an item has a finish and a soft edge (std.gfx3d.117) *(delegated)* | Accepted | 2026-12-26 |
| [1825](1825-gfx3d-flutter.md) | Leaves shake by `Mesh.flutter`, a number for each vertex of a mesh with `sway`: done in the vertex shader, gone from 40 units, not in shadows (std.gfx3d.118) *(delegated)* | Accepted | 2026-12-26 |
| [1826](1826-gfx3d-grass-carpet.md) | Grass closes to a carpet at the camera: `density` (1200) is the number close by, thinned faster behind and widened less (`grass_widen`), near squares drawn in parts, faint tufts; as many blades sent as 450 before | Accepted |
| [1827](1827-gfx3d-strands.md) | The shine of strands, for hair: `Finish.strand` and `strand_rough`, with `Mesh.combed`, add a white band and one in the hair's own color across the strands, which run down the item's picture, close to the eye only; the green of the roughness picture breaks them up (std.gfx3d.119) *(delegated)* | Accepted | 2026-12-26 |
| [1828](1828-gfx3d-water-ways.md) | `Veil.mirror`, `foam` and `by_wind`: water mirrors what the frame shows by walking this frame's depths and taking the color of the frame before, foams in threads where it is shallow, and ripples with the wind and its gusts; only the veils' shaders hold the code (std.gfx3d.120) *(delegated)* | Accepted | 2026-12-26 |
| [1829](1829-gfx3d-rain-splashes.md) | Rain's splashes are rings placed by the rain's square of the shadow map, `Scene.splashes`, off by default (std.gfx3d.121) *(delegated)* | Accepted | 2026-12-26 |
| [1830](1830-gfx3d-simplify.md) | `std.gfx3d.simplify`: far meshes made from a near one by edge collapse, by pixels or by triangles, off by a pixel at most by its own estimate; keeps borders, belts, joints and the cover of hair cards | Accepted |
| [1831](1831-gfx3d-wet-leaves.md) | In rain a cut-out (grass, leaves) gets no wet shine and no puddle and darkens half as much, since its upward normals mirrored the sun and lamps (std.gfx3d.123) *(delegated)* | Accepted | 2026-12-26 |
| [1832](1832-gfx3d-cloud-shadows.md) | `Scene.clouds`: the shadows of clouds drift over the land with the wind; one read of a repeating picture, laid out along the sun, multiplies the sun's share where the shadow map is read | Accepted | 2026-12-26 |
| [1833](1833-gfx3d-depth-on-surfaces.md) | Depth on surfaces, by the heights in a normal map's alpha | Accepted | 2026-12-26 |
| [1834](1834-gfx3d-soak.md) | `Finish.soak`: cloth drinks the rain, so it is wet on every side, darker, with a soft highlight and no mirror of water, at any distance; carried in the item's color, with no effect bit (std.gfx3d.126) *(delegated)* | Accepted | 2026-12-26 |
| [1835](1835-gfx3d-beads.md) | `Finish.beads`: drops of rain that stand on paint and glass, as many across the item's picture as it says; they follow the item, grow with the water and fade before they are too small to see; no effect bit (std.gfx3d.127) *(delegated)* | Accepted | 2026-12-26 |
| [1837](1837-gfx3d-snow.md) | Falling snow is `Scene.snow`, soft flakes in the rain's draw, out of focus near the eye (std.gfx3d.129) *(delegated)* | Accepted | 2026-12-26 |
| [1838](1838-gfx3d-lying-snow.md) | `Scene.snow_cover`: snow lies on what faces up and is open to the sky, in patches, joints first, matte and short of white, over water and soak; an effect bit of its own (std.gfx3d.130) *(delegated)* | Accepted | 2026-12-26 |
| [1839](1839-gfx3d-marks-on-surfaces.md) | Marks on surfaces are pieces cut out of the mesh | Accepted | 2026-12-26 |
| [1840](1840-gfx3d-grass-by-place.md) | Grass differs by place with a second picture of the ground, `growth`: tufts, density, dryness and height; dry grass has straw, seed heads and more soil; low blades at the feet, `blend` past the blades' end, `bend` (std.gfx3d.132) *(delegated)* | Accepted | 2026-12-26 |
| [1841](1841-gfx3d-smaller-picture-in-turns.md) | A frame drawn smaller for a fast turn: `Scene.shrink` and `prepare_shrinks`, a set of pictures kept for each size (std.gfx3d.133) *(delegated)* |
| [1842](1842-each-file-keeps-its-own-names.md) | Each file keeps its own names: a program's own `hash`, `Json` or `use std.path as fs` no longer changes what std and other modules mean, and a trait's default method means what the trait's file says (mod.unit.6) *(delegated)* | Accepted | 2026-12-26 |
| [1843](1843-gfx3d-wear.md) | `std.gfx3d.wear`: a garment of `std.chains` on a body's joints, blended as its own cloth is, with a capsule for each leg; `Garment.between` keeps the cloth between two chains out of them (`std.gfx3d.134`, `std.chains.13`) *(delegated)* | Accepted | 2026-12-26 |
| [1844](1844-gfx3d-fine-relief.md) | `Instance.fine`: a small normal map that repeats over an item, for pores, weaves and the grit of stone; how often and how strongly is in its finish, with which it fades; effect bit 268435456 (std.gfx3d.135) *(delegated)* | Accepted | 2026-12-26 |
| [1845](1845-gfx3d-live-environment.md) | Car paint and windows mirror the street as it is now: `Renderer.add_live_environment` and one `refresh_environment` a frame draw one side of the surroundings anew and fade each round in (std.gfx3d.136) *(delegated)* | Accepted | 2026-12-26 |
| [1846](1846-gfx3d-water-bends.md) | `Veil.bend` and `under`: water shows its bed where the bent light comes from, found by halving along its way in this frame's depths, and takes red before blue; the opaque items' picture is copied once, only when such water is drawn | Accepted | 2026-12-26 |
| [1847](1847-gfx3d-save-memory.md) | `renderer.save_memory()`: once a GPU has a mesh or texture only what picking and culling read is kept; off by default (std.gfx3d.138) *(delegated)* | Accepted | 2026-12-26 |
| [1848](1848-gfx3d-snow-on-grass.md) | Snow on grass: blades lower and white from the tip down, low ones gone first, as white as their ground far off so the field ends in no line, green and dry under a roof; a blade shader of its own, no effect bit (std.gfx3d.130) *(delegated)* | Accepted | 2026-12-26 |
| [1849](1849-gfx3d-packed-pose.md) | `Instance.bones`: a pose packed once, shared by the pieces of one body and handed to the GPU once (std.gfx3d.139) *(delegated)* | Accepted | 2026-12-26 |
| [1850](1850-gfx3d-street-walls.md) | A shop window shows the house across the street in its place: `refresh_environment(walls:)` names the box between the house fronts, and what mirrors the live street looks at the point where its line meets the box (std.gfx3d.140) *(delegated)* | Accepted | 2026-12-26 |
| [1851](1851-gfx3d-clouds-with-volume.md) | `Clouds.thick`: the clouds that shade the land stand in the sky with volume, worked out in a picture a third as wide and laid over the frame by its depths (std.gfx3d.141) *(delegated)* | Accepted | 2026-12-26 |
| [1852](1852-gfx3d-dyes.md) | Cloth is dyed while it is drawn: one cut, a slot for each pixel and a row of colors an outfit (`Renderer.add_dyes`, `Instance.dye_row`); from half its size down each row has a picture of its own (std.gfx3d.142) *(delegated)* | Accepted | 2026-12-26 |
| [1853](1853-compare-memory-by-vectors.md) | `==` on `bytes` and on lists of numbers, and the orderings on `bytes` and `str`, compare 32 bytes a step from 64 bytes and by words below, reading only bytes of the two; float lists keep NaN unequal and `-0.0` equal to `0.0`; `str ==` stays the short loop in place *(delegated)* | Accepted | 2026-12-26 |
| [1854](1854-float-min-max-in-line.md) | `min` and `max` of `float` and `f32` are the operations `fmin` and `fmax`: one to three instructions on x86-64 with the NaN case out of line, three without a branch on ARM64; the same bits as the call, vector loops as before *(delegated)* | Accepted | 2026-12-26 |
| [1855](1855-binary-pushes-in-loops.md) | A loop that only copies floats by `push_f32_le` is one call that converts by vectors; other loops of binary pushes ask for their room in front and keep the length in a register, and pushes in a row test the room once; the length is in the list at every trap, call and exit *(delegated)* | Accepted | 2026-12-26 |
| [1857](1857-gfx3d-packs-quickly.md) | `gfx3d.packed(texture, BC7, quick: true)`: blocks in one mode with no search, 20 to 190 times as fast and a decibel or so farther from the picture, for pictures made while a game loads *(delegated)* | Accepted | 2026-12-26 |
| [1858](1858-renderer-is-a-handle.md) | A std.gfx3d `Renderer` is a handle to one locked state: copies and tasks share it (std.gfx3d.144) *(delegated)* | Accepted | 2026-12-26 |
| [1859](1859-vector-loops-test-distances.md) | A vector loop may read and write one list at different places when the distance between them is one no pass reaches: known when compiling, or tested once in front of the loop (native.vec.8); the transforms of `std.audio` take a quarter to a third less time *(delegated)* | Accepted | 2026-12-26 |
| [1860](1860-float-copies-in-nested-loops.md) | The one-call float copy of ADR 1855 also serves a loop inside another loop, whose list changes from pass to pass, and such a loop no longer asks for room in front (type.bytes.17) *(delegated)* | Accepted | 2026-12-26 |
| [1861](1861-start-up-image-on-linux.md) | `ail build` on Linux keeps the computed constants in a start-up image, as on macOS (ADR 1191): a program that uses `std.unicode` starts in 0.55 ms instead of 3.6 ms, Lyric Studio's tool in 1.05 ms instead of 8.4 ms *(delegated)* | Accepted | 2026-12-26 |
| [1862](1862-release-of-values-an-expression-only-reads.md) | A unique value that an expression makes and only reads (`file.open(p)?.size()`), or that waits in a half-built call or literal, is released when its statement ends (own.uniq.7) *(delegated)* | Accepted | 2026-12-26 |
| [1863](1863-gfx3d-standing-water-mirrors-evenly.md) | Puddles and other standing water mirror the frame before the way water does: the same places in every pixel, up to 24, and a fade towards a miss, so no pattern of dots (std.gfx3d.145, amends std.gfx3d.84) *(delegated)* | Accepted | 2026-12-26 |
| [1864](1864-gfx3d-quality-levels.md) | Quality levels: `gfx3d.low()`, `medium()`, `high()` and `ultra()` give a `Level`, a plain value, and `Scene.at_level` takes away or limits what the scene asks for; weather, marks, fog and lamps stay (std.gfx3d.146) *(delegated)* | Accepted | 2026-12-26 |
| [1865](1865-gfx3d-level-for.md) | A game's quality level is chosen by drawing its own view at each level: `Renderer.level_for` returns the first with nine frames in ten under 0.7 of the frame time, `Renderer.card` names the card a saved level was measured on (std.gfx3d.147) *(delegated)* | Accepted | 2026-12-26 |
| [1866](1866-start-up-image-on-windows.md) | `ail build` on Windows keeps the computed constants in a start-up image too, in an ordinary `.data` section: about 4 ms off the start of a program that uses `std.unicode`, 7 ms off Lyric Studio's tool (under Wine) *(delegated)* | Accepted | 2026-12-26 |
| [1867](1867-gfx3d-size-in-the-budget.md) | When frames run late the budget of `std.gfx3d.detail` turns the size drawn first and then the detail, gives back what does not help, and `at_least()` says when nothing is left (`set_sizes`, `shrink`; std.gfx3d.148) *(delegated)* | Accepted | 2026-12-26 |
| [1868](1868-one-answer-for-one-module.md) | A file has the same errors from `ail check` as the program and as an imported module (mod.unit.7), held by the gate suite `samecheck` over the mistakes tests, spec examples, test cases and std *(delegated)* | Accepted | 2026-12-26 |
| [1869](1869-record-reads-without-bounds-tests.md) | Native: a loop that counts the whole records of a flat buffer (`for k in 0..b.len() / 64`) reads each record with no bounds test and one address (native.range.1): 12 floats of a record in 13.6 ns instead of 26.2, a crowd of 1,000 people drawn with 5.5% less processor time *(delegated)* | Accepted | 2026-12-26 |
| [1870](1870-scans-that-go-on-after-a-hit.md) | Native: a loop that does something at a few elements and goes on (line ends, commas, quotes) skips the others 32 bytes at a time (native.vec.16): the lines of a request's head in 0.18 ns a byte instead of 0.37, 4 to 7% less server time a request in Allium with a browser's head *(delegated)* | Accepted | 2026-12-26 |
| [1875](1875-gfx3d-open-probes.md) | Probes in the open are handed to the card without being made: `Renderer.update_open_probes(handle, grid, sides, share)` and `probes.in_the_open`, under 1 ms for 8,192 probes (std.gfx3d.149) *(delegated)* | Accepted | 2026-12-26 |
| [1878](1878-gfx3d-level-steps.md) | A game that chooses its 3-D quality tries smaller pictures of the better levels before a lower level (`gfx3d.level_steps`; std.gfx3d.150) *(delegated)* | Accepted | 2026-12-28 |
| [1879](1879-gfx3d-clouds-a-quarter-a-frame.md) | Clouds with volume: a graphics card works a quarter of them out in each frame and moves the rest along with the camera and the wind; a still view stays exact (std.gfx3d.151, amends std.gfx3d.141) *(delegated)* | Accepted | 2026-12-28 |
| [1881](1881-gfx3d-grass-in-a-few-draws.md) | On Metal a field of grass is a few draws of instances of up to 256 blades, not one draw a square (std.gfx3d.95) *(delegated)* | Accepted | 2026-12-28 |
| [1882](1882-gfx3d-rain-cover-a-picture-late.md) | A picture reads the cover over rain and snow as the picture before drew it, with its place then; the first with a cover, and one after a jump, read their own; two drawings in turn, 8 MB from the first rain (std.gfx3d.85) *(delegated)* | Accepted | 2026-12-28 |
| [1883](1883-gfx3d-order-among-see-through.md) | Particles and the soft edges of hair are drawn in their place among see-through items, by distance, in at most 16 places a frame; a picture with neither is the same to the bit (std.gfx3d.152, amends std.gfx3d.40 and std.gfx3d.113) *(delegated)* | Accepted | 2026-12-28 |
| [1884](1884-gfx3d-grass-worked-out-once.md) | On Metal, with the sun's shadows, a compute pass works each blade of grass out once and leaves out those that draw nothing; the pixels look up the shadow (std.gfx3d.95) *(delegated)* | Accepted | 2026-12-28 |
| [1885](1885-gfx3d-clean-probes-shader.md) | `std.gfx3d`: on Metal, probes with nothing between them are drawn by a mesh shader without the slow sum, and `prepare` makes both (std.gfx3d.153) *(delegated)* | Accepted |
| [1886](1886-gfx3d-order-set-by-the-game.md) | `Instance.order`: a see-through item with a lower number is drawn first, so a lake at -1 lies under all that stands on it; one number goes by distance (std.gfx3d.154, amends std.gfx3d.11 and std.gfx3d.152) *(delegated)* | Accepted | 2026-12-28 |
| [1887](1887-gfx3d-meshes-share-card-memory.md) | On Vulkan meshes share blocks of the card's memory, and a mesh or texture that is dropped or replaced is let go once the card has finished the frames that draw it, with no wait (amends std.gfx3d.20) *(delegated)* | Accepted | 2026-12-28 |
| [1888](1888-gfx3d-meshes-ride-with-the-frame.md) | On Vulkan a mesh that is added or replaced is copied to the card by the next frame's own commands, so `update_mesh` waits for nothing (amends std.gfx3d.20 and .73) *(delegated)* | Accepted | 2026-12-28 |
| [1890](1890-gfx3d-pictures-ride-with-the-frame.md) | On Vulkan a picture that is added or replaced is copied to the card by the next frame's own commands, so no frame waits for it (amends std.gfx3d.17, .30 and .74) *(delegated)* | Accepted | 2026-12-29 |
| [1891](1891-gfx3d-pictures-share-card-memory.md) | On Vulkan pictures share blocks of the card's memory, in a set apart from the meshes', so a picture that arrives makes no allocation of its own *(delegated)* | Accepted | 2026-12-29 |
| [1893](1893-gfx3d-what-stands-in-grass-keeps-its-color.md) | The ground under grass no longer colors what stands on it: cut-outs and what bends (std.gfx3d.115) *(delegated)* | Accepted | 2026-12-29 |
| [1894](1894-app-window-background.md) | An app chooses the color its window shows where nothing is drawn, such as while it grows: `App.background(self) int?` (std.app.57) *(delegated)* | Accepted | 2026-12-30 |
| [1895](1895-gfx3d-file-until-second-buffer.md) | A 3-D view that copies its frames removes their file when the host has shown the second buffer, so a late redraw of the surface before a resize cannot take it away unopened (std.gfx3d.35) *(delegated)* | Accepted | 2026-12-30 |
| [1896](1896-gfx3d-effects-from-bit-32.md) | Metal's shaders of `std.gfx3d` read a second word of effects, for bits 32 to 62; `gfx3d.EXTRA_ALL` is the one list, checked by `tools/check-msl.py` *(delegated)* | Accepted | 2026-12-30 |
| [1897](1897-a-program-may-have-65535-files.md) | A program may have 65,535 files, generated code and manifests counted with them (mod.unit.8) *(delegated)* | Accepted | 2026-12-30 |
| [1898](1898-ready-built-toolchain-and-installers.md) | Releases carry ready-built toolchains for the four hosts, installed by `install.sh` and `install.ps1` *(delegated)* | Accepted | 2026-12-31 |
| [1899](1899-language-version-0-3.md) | The language version becomes 0.3: `ail new` writes `ail 0.3`, `ail 0.1` and `ail 0.2` trees stay accepted, `fix --migrate` rewrites the line *(delegated)* | Accepted | 2026-12-31 |
| [1900](1900-starter-projects.md) | `ail new --tool\|--web\|--app` starters, `-` in a name, and `ail run` naming the window host (tool.new.7, std.app.10) *(delegated)* | Accepted | 2026-12-31 |
| [1901](1901-build-cache-size-limit.md) | The build cache keeps its 64 most recently used programs up to 1 GiB in all, and clears what killed builds left (native.build.5) *(delegated)* | Accepted | 2026-12-31 |
| [1902](1902-gfx3d-picture-stays-while-resized.md) | A 3-D view that is resized keeps its old picture on screen until the first one of the new size is there: `viewoff` with `"keep":true` (std.gfx3d.35) *(delegated)* | Accepted | 2027-01-01 |
| [1903](1903-a-quarter-of-the-pool-marks.md) | Native low-pause: beside a quiet pool the first quarter of the workers mark, at least three, and every idle one once the mark falls behind (amends 1764) *(delegated)* | Accepted | 2027-01-01 |
| [1904](1904-a-release-is-its-own-seed.md) | A release is its own seed (`ail/v0.3.1/`), dated seeds live between releases; `seed-prune.sh` keeps what a release pins (amends 1210, 1043) | Accepted | 2027-01-01 |
| [1905](1905-gfx3d-new-factor-keeps-the-window.md) | `view.set_upscale` in play makes again only surfaces of the scene's own size; the window and surfaces of the view's size stay (std.gfx3d.65) *(delegated)* | Accepted | 2027-01-01 |
| [1906](1906-test-runs-at-once.md) | `ail test` runs at once don't meet: a hidden `.ail` file is outside its module, and `std.random` starts from the system's random source (mod.unit.1, std.random.3) *(delegated)* | Accepted | 2027-01-01 |
| [1907](1907-rain-and-snow-carried-by-a-changing-wind.md) | Rain and snow drift by the way a changing wind has come (`Scene.blown`, std.gfx3d.155) *(delegated)* | Accepted | 2027-01-01 |
| [1908](1908-memory-limit-of-a-container.md) | `os.memory_limit()` tells a program its container's or job's memory limit (std.os.11) *(delegated)* | Accepted | 2027-01-01 |
| [1909](1909-time-limit-for-each-test.md) | `ail test --timeout MS` sets the time limit for each test (test.time.1) *(delegated)* | Accepted | 2027-01-01 |
| [1910](1910-long-paths-on-windows.md) | Long paths work in `std.fs` on Windows (std.fs.62) *(delegated)* | Accepted | 2027-01-01 |
| [1912](1912-experts-by-simd-groups.md) | `std.gpu` on Metal: a mixture's experts by SIMD groups, a batch's tokens grouped by expert (std.gpu.62) *(delegated)* | Accepted | 2027-01-01 |
| [1913](1913-token-decoder-grows-and-file-order.md) | `std.gpu.token`: caches that grow (`Decoder.grow`, `Prefiller.grow`), q and k rows in a GGUF file's order (`TokenCfg.pairs`), a smaller prefill scratch, `Decoder.only`, `Buffer.discard` (std.gpu.3, std.gpu.46, std.gpu.51) *(delegated)* | Accepted | 2027-01-01 |
| [1914](1914-gfx3d-lamp-sides.md) | A lamp's shadow squares draw only what reaches them, and Vulkan keeps those where nothing changed (std.gfx3d.58) *(delegated)* | Accepted | 2027-01-01 |
| [1915](1915-gfx3d-lamp-shadow-edges.md) | The edge of a lamp's shadow runs evenly: texels count by how much of them is covered (std.gfx3d.58) *(delegated)* | Accepted | 2027-01-01 |
| [1916](1916-cuda-half-sums-and-shifts.md) | Half sums for cooperative matrices (`coop_half16x16_acc`, `Device.coop_half_sums`), `f16x2` arithmetic, and shifts for constant divisors on CUDA (std.gpu.72) *(delegated)* | Accepted | 2027-01-01 |
| [1919](1919-gfx3d-steady-smoothing.md) | Smoothing over frames stays sharp in motion: read by Catmull and Rom's curve, `Smoothing.still_within` and `beyond` (std.gfx3d.70) *(delegated)* | Accepted | 2027-01-01 |
| [1926](1926-gfx3d-soft-particles.md) | `Particles.soft` fades particles where they meet a surface (std.gfx3d.156) *(delegated)* | Accepted | 2027-01-01 |
| [1927](1927-gfx3d-plan-reads-items-once.md) | A frame's plan reads each item once: `Places.marks` and `Places.uses`, looks written while items are grouped (std.gfx3d) *(delegated)* | 2027-01-01 |
| [1928](1928-gfx3d-contrast-keeps-hue.md) | Contrast that keeps the hue: `Look.keep_hue` pushes the three colors by one factor (std.gfx3d.76) *(delegated)* | 2027-01-01 |
| [1930](1930-gfx3d-short-indices.md) | A mesh of at most 65,535 vertices has 16-bit indices (std.gfx3d.157) *(delegated)* | Accepted | 2027-01-01 |
| [1932](1932-gfx3d-far-and-soft-shadows.md) | Far shadows are one more square of the map; soft edges grow with the caster's distance (std.gfx3d.158, .159) *(delegated)* | Accepted | 2027-01-01 |
| [1933](1933-gfx3d-items-come-and-go.md) | Items that come and go leave the others as they are: `Scene.place` finds each again, only what changed near a shadow square has it drawn anew (std.gfx3d.58, std.gfx3d.104) *(delegated)* | 2027-01-01 |
| [1934](1934-gfx3d-flat-mirror.md) | Shop windows and wall mirrors show the scene as it is now: one picture from behind the glass (std.gfx3d.160) *(delegated)* | Accepted | 2027-01-01 |
| [1935](1935-gfx3d-far-backdrop.md) | Far hills and woods can be kept as a picture behind the frame, redrawn a side at a time when the game says (std.gfx3d.161) *(delegated)* | Accepted | 2027-01-01 |
| [1936](1936-gfx3d-light-kept-to-the-end.md) | With `Grade.hdr` light brighter than white is kept to the end of the frame and the tone is applied last (std.gfx3d.162) *(delegated)* | Accepted | 2027-01-01 |
| [1938](1938-gguf-on-metal-side-by-side.md) | `std.gpu` on Metal: the step's attention by matrix blocks, prompt tiles of 256 threads, independent jobs side by side (`gpu.Job.beside`; std.gpu.50, .51, .55, .64) *(delegated)* | Accepted | 2027-01-01 |
| [1939](1939-gfx3d-materials.md) | A material is one thing worn by many items, and its rule is one AIL function that the GPUs run too (std.gfx3d.163) *(delegated)* | Accepted | 2027-01-01 |
| [1940](1940-gfx3d-material-places.md) | A material differs by piece, patch, shape and age, with noise every renderer agrees on (std.gfx3d.164) *(delegated)* | Accepted | 2027-01-01 |
| [1941](1941-gfx3d-patterns.md) | `std.gfx3d.pattern`: color, heights and roughness of brick, boards, asphalt and flaking paint from one description, with no seam (std.gfx3d.165) *(delegated)* | Accepted | 2027-01-01 |
| [1942](1942-gfx3d-steadied.md) | `gfx3d.steadied`: the smaller sizes of a roughness picture hold what the bumps would do (std.gfx3d.166) *(delegated)* | Accepted | 2027-01-01 |
| [1943](1943-gfx3d-clear-layer-lines.md) | `Material.clear` and `Material.brush`: lacquer over a surface and highlights drawn out across brushed lines, by rules every renderer shares (std.gfx3d.167, .168) *(delegated)* | Accepted | 2027-01-01 |
| [1945](1945-driver-calls-count-as-parked.md) | A thread in a long call of the Vulkan driver counts as parked for the collector (mem.gc.2) *(delegated)* | Accepted | 2027-01-01 |
