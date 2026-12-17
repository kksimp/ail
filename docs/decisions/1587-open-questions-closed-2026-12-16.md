# 1587. Twenty-one open questions closed, 2026-12-16

- **Status:** Accepted
- **Date:** 2026-12-16
- **Decided by:** Kaleb (decision cards, 2026-12-16); OQ-120 and OQ-144 change designer-made ADRs 0066 and 1103 (kept, and chosen)
- **Topic:** Language design
- **Resolves:** OQ-006, 023, 029, 030, 037, 050, 060, 091, 092, 093, 095, 120, 122, 123, 135, 136, 137, 138, 139, 140, 144

## Decisions

| Question | Decision |
|---|---|
| OQ-006 chapter outline | The provisional list in `docs/spec/README.md` is approved. |
| OQ-023 backend-ready core subset | Met by the core design ([ADR 0086](0086-finish-core-design-before-stage-2.md)) and the self-hosted compiler. Closed. |
| OQ-029 `a?.b` | Not added. Optionals stay on `else`, `?` and `if` binding (about 8 uses in 148,000 lines). |
| OQ-030 error sets | A public function names its error type; `?` converts an inferred set into it, with a diagnostic when a member is missing. Inference stays inside a module. |
| OQ-037 associated types | Both: associated types for one-per-implementer traits (`Iterator.Item`), type parameters for many-per-type traits (`From[T]`). |
| OQ-050 unique values in generics | Yes, with an opt-out bound `[T unique]`; also opens `move self` in traits. Designed with the file and socket types; **not built**, and its syntax gets the designer's sign-off at design time. |
| OQ-060 loop invariants | Not added; `assert` in the loop covers the run-time case. Enum invariants and writes through `mut` parameters revisit with any prover. |
| OQ-091 field attributes for derives | (a): a derive declares the attribute names it reads; unknown names stay errors. Built when a program needs a rename. |
| OQ-092 type information in constants | (a): `type_info[T]()` in compile-time code only, with `assert` in constants. Built when a use appears. |
| OQ-093 generated items | (a): deferred until a real use appears. |
| OQ-095 compile-time limits | (a): keep `ct.eval.3`; a package manifest may raise the step limit. |
| OQ-120 unique values | (a): scope-end cleanup stays ([ADR 0066](0066-unique-resource-types.md)); a stray child is killed by its `Drop` (`std.proc.7`). |
| OQ-122 `t[i][j]` on a 1-D tensor | (a): a second index on a 0-dimensional tensor is a compile-time error; `std.tensor.15` is unchanged. **Not built.** |
| OQ-123 `bytes == str` | (a): stays a type error; write `b.text() == s`. |
| OQ-135 rules without a tool | Approved as recommended: an `ail fix` rewrite (new rule IDs) for `gen.anon.2` and `type.enum.4`; `ail effects --copies` for `own.copy.1`; an x86-64 `cpuid` start-up stub in `compiler/obj/` for `plat.isa.3`; `ct.eval.4` with the build cache. **Not built.** |
| OQ-136 typed buffer for FFI | (a): `mem.alloc`/`free` and `mem.cstr` stay. |
| OQ-137 inline assembly | (a): CPU intrinsics only in `driver` packages. |
| OQ-138 LLM runner in AIL | Resolved: ail-llm runs models in AIL. |
| OQ-139 whole-value copies | (a): passes keep taking `mut` and editing in place. |
| OQ-140 computed `@observe` values | (a): fields only. |
| OQ-144 methods on distinct types | A: methods keyed by the declared type; the checker records each receiver's declared type and the erasure rewrites the call. **Not built.** |

## Also decided on 2026-12-16

- Native `std.ui` ([ADR 0863](0863-native-std-ui-through-the-app-host.md)) is deferred until an app needs it; apps draw through `std.app`.
- The ADRs marked "experimental in 0.3" split by kind at the 0.3 claim: hardware kernels, GPU and Neural Engine
  features stay experimental; the std modules (ADR 1305) get a stabilise-or-drop audit first.
- The heap floor that bounds the heap with threads is opt-in (`AIL_GC_BOUND=1`, amends [ADR 1560](1560-gc-pause-counts-held-threads.md)); the default is unchanged.
- #2545 (frame-resident list literals, ADR 1558) is dropped.

## Rejected alternatives

Each question's other options stay in its entry in [open-questions.md](../open-questions.md): they were considered
there and the decisions above name the one chosen.
