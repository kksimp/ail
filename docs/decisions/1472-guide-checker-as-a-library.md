# 1472. `compiler/guide`: what may follow an unfinished program, as a library for guided decoding

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer unparked kksimp/ail#1637
  (2026-12-03) and approved the ail-llm ideas that use it; where the entry lives was settled with the coordinator. No syntax is added.
- **Topic:** 20 — AI semantic API
- **Spec rules:** none (a library of the compiler; the grammar it reads is gram.ebnf.1)
- **Relates to:** kksimp/ail#1637, kksimp/Ail-LLM#100, kksimp/ail-train#38, [ADR 1108](1108-grammar-file.md)

## Context

A model that writes AIL is decoded one token at a time. ail-llm's checker gate (Ail-LLM `docs/GATE.md`) already showed the
value of checking as it goes: running `ail check` on each finished line took an untrained 1.5B model from 4 to 15 of 20
programs that check clean. But it spawns `ail` once a line (21 ms) and can only look back. To constrain the next token
(mask the pick, feed forced runs as drafts, compute only the head rows of legal tokens), the runner needs an answer in
process, once a token, on text that is unfinished by construction.

## Decision

- **Where.** A module of the compiler, `compiler/guide/`, used by another package as a path dependency on the compiler
  directory: `dep ailc path DIR/compiler caps fs,env,proc,clock,random` in its `ail.pkg`, then `use ailc.guide`. ail-llm
  already clones the pinned AIL commit (`.ail-src`), so nothing new is fetched. `guide` is the one compiler module whose
  public names are a stable API: `guide.new()`, `Guide.follow(text) Follow`, `Guide.viable(text) bool`,
  `Guide.check_prefix`, `Guide.names`, `Guide.expected` and the fields of their answers. Other compiler modules stay internal and may change in any commit.
- **Level 1: the lexer and the grammar.** The answer comes from the compiler's own lexer (`syntax.lex`) and an Earley
  recogniser built at start from `docs/spec/grammar.ebnf` (copied into `compiler/guide/grammar_text.ail` by
  `tools/guide/gen-grammar.py`; the docs gate runs it with `--check`). `tools/check-grammar.py` proves that the grammar
  accepts every file that compiles, so the guide is **sound**: it never rules out text that could still become a program
  that checks. It is not complete: the grammar is wider than the parser, and types and names are not checked yet.
- **The answer** (`Follow`): `dead` (nothing after the text makes a program), `open` (the text ends inside a string, a
  character or a comment, or where the lexer cannot read it: anything may follow), the unfinished token at the end
  (`partial`: `pri`, `=`, `12`), the reserved and contextual words and the symbols that may come next (each starting with
  `partial`), the classes (`NAME`, `INT`, `FLOAT`, `CHAR`, `BYTES`, `STRING`, `NEWLINE`, `EOF`), at the start of a line
  the indentation widths it may take, and `forced`, the text that must come next when only one can (`n` after `for x i`).
  A symbol that nothing longer may replace counts as complete (`use std.` answers `NAME`).
- **The unfinished end.** The text is lexed with a newline added; every token the lexer adds to end the file then lands
  on the line after it and is dropped. The NEWLINE of the last line is the lexer's guess and is dropped too. At the start
  of a line the NEWLINE above is uncertain (a line that starts with an operator or `.name` takes it back, lex.stmt.2), so
  both readings are tried. A bracket left open (lex.stmt.2) is expected; an indentation error on the last line
  (lex.block.*) is final.
- **Text the parser always rejects** (amended 2026-12-12, kksimp/ail#2574; Decided by: AI (delegated, ADR 0076)). Level 1
  is `dead` after a lexer error no later text removes: a character no token starts with, `f"..."`, `//`, `/*`,
  `format!` and the other habits of gram.foreign.1, a `;` (lex.stmt.3). Such an error counts only when no string, char
  or bytes literal is left open at or after its line, since an open one may make the lexer read text as code (a lifetime
  on the last line may still become a char). An `else if` after the block of an `if` or `elif` is `dead` (expr.if.1: the
  parser asks for `elif`), and `if` is not offered after that `else`; the one-line `if c then a else if d then b else e`
  stays. `x in xs` outside a `for` was already `dead` in the grammar.
- **Incremental.** The chart has one column a token: a call compares the new tokens with the last call's, drops the
  columns after the first difference and feeds the rest. The text before the last line that starts a declaration in
  column 1 is lexed once and kept (the lexer starts afresh at such a line, gram.rec.5); when it grows by whole
  declarations only the added part is lexed. A call relexes the current declaration only.
- **The prefix verdict.** `Guide.check_prefix(text, std) Verdict` checks a program cut at a line end in process, as
  `ail check` checks a file (`load.load_with` with the text given, then the checker), with `std` the standard
  modules' directory. The text is closed first: a `todo` body where the last line must open a block, a `_ => todo` arm
  in each open `match`. Each error is then sorted. **`pending`** means later text may settle it. That covers a name,
  type, method or field the text may still declare (unless the checker offers a fix, as for `len(x)`), the rules that
  only mean "not written yet" (trait.impl.3, trait.decl.1, type.coll.13, err.use.2, conc.task.5), an unfinished line or
  open bracket, and an `if` on the last line when the next line could continue it. **`error`** means no later text
  removes it. An error counts only when it survives every closing: none after the last line, a `todo` ending each open
  block, and a body under a last line that may open one. `mod.main.1` is dropped, because a `main` usually comes last.
- **Names (levels 2 and 3).** `Guide.names(text, std) Names` lists what may stand at the end of the text. After `x.` it
  gives the fields and methods of `x`'s type. Elsewhere it gives the locals in scope, the module's functions, types,
  constants and enum variants, the modules it may name (the standard modules need no `use`, std.use.4) and the free
  built-ins. Each entry has a kind and a type or signature, and every entry starts with the unfinished name at the end.
  The facts are the checker's own, the ones `ail api --locals` and `--type` read (`check.analyze`). The guide closes the
  text as the prefix verdict does, with the statement at the end replaced by a probe binding, `guide_probe_value :=
  RECEIVER`, whose type is the receiver's. The methods of the concurrency handles are those `compiler/check/conc.ail` types;
  the methods of a std type (`file.Reader`) are its module's. Built-in methods come from `docs/design/builtin-methods.txt`, which
  `check-method-table.py` keeps in step with the checker; `gen-grammar.py` copies it into `methods_text.ail`. **Names
  rank; they never forbid.** A name the text declares further down is missing, so a runner uses the list to rank or repair, and
  only `follow` to mask.
- **The expected type (level 4).** `Guide.expected(text, std) Expected` gives the type the value at the end of the
  text must have and what in scope fits it, best first: the checker's answer for a `uhwhatnow?` hole (expr.hole.3, ADR
  0868) put where the next value goes, with the brackets the last statement leaves open closed after it. The checker types no argument of a call with the
  wrong count (expr.call.1), so a call short of arguments gets a `todo` for each missing one and is checked again. After `p.` the
  hole stands where the path starts and only the fits that start with it are kept (`p.name`, `p.area()`). A place that
  takes any type (`x := `) is unknown, as is one where no value may start. A runner uses it to rank the names of
  `names` and to pick an argument, never to mask.

## Measured

Cloud container, 4 shared cores, every character of a program fed in order, as a model writing it would (the harness
builds each prefix string, which the times include):

| program (corpus) | chars | mean | p50 | p99 |
|---|---|---|---|---|
| a_star_grid | 3,807 | 111 µs | 82 µs | 416 µs |
| chess_move_validator | 5,172 | 68 µs | 49 µs | 252 µs |
| stack_vm | 5,829 | 82 µs | 61 µs | 269 µs |

About one call in 200 takes 1.5 to 2.5 ms, at a steady interval of about 100 characters whatever the text: collector
pauses, not the recogniser. Most of a call is relexing the current declaration (the lexer reads about 50 ns a byte); the
chart costs a few microseconds a token.

Prefix verdict: about 1.8 ms a check on 4 to 6 KB programs, against 21 ms for a spawned `ail check`. Over every line
prefix of the 300 corpus programs (29,767 checks) there is no `error`; on the 463 programs of `tests/mistakes`, the
whole file is an `error` in 435 (the rest are `pending`: a name never declared, which a finished text turns into an
error).

Names: at every `x.m` and call `f(` of the 300 corpus programs (17,431 places), the checker could see the place in
15,389 (88%; the rest are receivers broken over lines or unfinished statements), and the name written there was listed
in 15,180 of those (98.6%). About 2.3 ms a call, so a runner asks once per name position, not per token.

Expected type: at every call argument and `return` value of the 300 corpus programs that starts with a name (7,259
places), the checker named the type in 5,447 (75%; most of the rest are the first argument of `assert_eq` or `print`,
which take any type). The name written there was the first fit in 2,959 of those (54%) and among the eight shown in
3,942 (72%). About 2.7 ms a call.

The guide keeps a `load.LoadCache` (`compiler/load/cache.ail`): the prelude's modules, the lexed prelude and the parsed
standard types, keyed by their text, so each check after the first skips them. A load of a 6 KB program goes from about
1.4 ms to 0.9 ms, and an `expected` call from 2.4 ms to 2.1 ms, with the same answers; the rest is lexing, parsing,
resolving and checking the program itself.

Soundness: every prefix of every file `tools/check-grammar.py` checks (3,384 files, 4.98 million prefixes), cut at each line
start, line end and word boundary, is never `dead`; every character prefix of the three programs above is never `dead`.

## Rejected alternatives

- **A copy in `std`.** A second lexer and grammar would drift from the compiler's; the guide uses the lexer every build
  uses.
- **Probing the compiler's parser with each candidate token.** The parser is recursive descent with recovery: it would
  need one parse of the whole prefix per candidate (about 90 token kinds), and its recovery accepts broken text. Earley over
  the checked grammar gives every expected terminal from one column.
- **Spawning `ail check` (the gate's way).** 21 ms a check, and it only says whether a finished line is wrong, not what may
  come next.
- **A grammar written by hand into AIL tables.** `grammar.ebnf` is the grammar the docs show and `check-grammar.py`
  verifies; generating from it keeps one source.
- **Answering about model tokens.** The guide answers about text; the runner maps its vocabulary (a token may span several
  lexemes) by asking `viable(prefix + piece)`, which reuses the chart, for the candidates it considers.
