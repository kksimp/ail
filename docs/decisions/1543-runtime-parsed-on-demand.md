# 1543. Native: the runtime's function bodies are parsed when a program reaches them

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (built executables are byte-identical)
- **Builds on:** [ADR 0393](0393-native-modules.md) (the runtime functions a program reaches)

## Context

`ail build` lexes and parses the whole native runtime (`compiler/rt/native/`,
about 64,000 lines and 3,400 functions) for every program, and since ADR 0393
lowers only the functions the program reaches: a few hundred for most
programs. On a cold `ail build examples/hello.ail` lexing and parsing the
runtime was most of the build (callgrind: lexer 38%, parser 32% of
instructions, almost all of it runtime text).

## Decision

1. `runtime_with` (compiler/main.ail) calls `mir.rt_parse` on the joined
   runtime text. It finds each column-1 `fn`: the signature runs until its
   parentheses close, the body over the indented lines up to the next column-1
   item. The body's first line becomes `todo` and its other lines become empty,
   so every line keeps its number, and the text is lexed and parsed once.
   Constants, signatures and every declaration are whole; `declare_all` reads
   only those.
2. Each held-back function's own text (signature and body) and its first line
   ride in its `FnDecl.doc`, behind a marker that no `##` comment can produce.
3. `lower_rt` lowers `self.rt_full(decl)`: on first reach, the function's text
   is lexed, its token lines are shifted to the joined text's numbering, and it
   is parsed. Positions, and so the executable, are the same as a whole parse.
4. A syntax error in a reached function's body is a build problem naming the
   function. A syntax error in the stubbed text fails as before, each file then
   parsed alone to name it.

## Consequences

- Cold `ail build examples/hello.ail` (cloud Linux, no build cache): about
  1.0 s to 0.48 s. Executables are byte-identical to the eager parse for the
  programs listed in the PR, on all four targets.
- A syntax error in a runtime function no program reaches no longer fails a
  build. `ail fmt --check` parses each runtime file whole, in
  `tools/gate/ready-check.sh` for the files a branch changes and in
  `tools/gate/batch-checks.sh` for all of `compiler/`, so it is still caught.
- The runtime keeps its one rule: column-1 lines are items. A column-1 line
  inside a function body (a multi-line string, say) would end the body early;
  the chunk then fails to parse as one function and the build says so.

## Rejected alternatives

- **A field on `ast.FnDecl` for the held-back text.** Clearer than `doc`, but
  it changes the AST's JSON (`ail api --ast`, api.ast.1) and its goldens for
  a compiler-internal need.
- **Passing the runtime text to `lower_package`.** It changes the signatures of
  `lower_module`, `lower_package` and their callers in a hot file (ADR 0823).
- **Caching the parsed runtime on disk.** Needs an AST serialisation that is
  faster than the parse and a cache key over the runtime files; parsing only
  what is reached removes most of the work without either.
- **Shifting lines by padding the chunk with blank lines.** The lexer would
  walk tens of thousands of empty lines per function.
