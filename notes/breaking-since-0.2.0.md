# Changes since AIL v0.2.0 that can break a valid 0.2.0 program

Range: 8db7cc76 (v0.2.0) to e2f012db (main, 2026-12-21). Seed 2026.12.13a (f7a785d4) has every entry here unless marked **main only**.

How this was made: ADRs, spec diff, a diff of the public std types and signatures, changed test expectations, the CHANGELOG and seed change lists. Nothing was compiled, so a stricter checker case with no ADR or changed test could be missing. Checking your program on the new pin is the proof.

The language version is still `ail 0.2`; manifests need no edit.

## A. Can stop compiling

| What | Source | Update |
|---|---|---|
| `match` on `app.EventKind` with no `_` arm: new variants `Presented`; `Compose`, `Open` (**main only**) | std.app.40, .44, .46; #2868 | add a `_ =>` arm |
| `match` on `app.Op` with no `_` arm: new `StrSpaced`, `StrStyled`, `ClipRound`; `StrFeatures`, `Cursor`, `Tip`, `Caret` (**main only**) | std.app.36-44 | add `_ =>` |
| `match` on `args.SpecKind`: new `Count`, `Many` | std.args.12 | add `_ =>` |
| `match` on `proc.ProcKind`: new `OverMemory` (**main only**) | ADR 1640 | add `_ =>` |
| Building `args.Spec` (new `envvar`), `fs.Entry` (new `mode`) or `term.Term` (new `alt`) by struct literal | std.args.10 | use the builder functions, or add the field |
| A method named `size` with another signature in `impl app.App for T` | std.app.35, the trait gained `size(self) WindowSize?` | rename your method |
| `r.close()` on an immutable `file.Reader` binding: the receiver was `move self`, now `mut self` | ADR 1341 | declare `mut r` |
| A package module named like a **built-in** module (`ui`, `fs`, `net`, `io`, `os`, `env`, `path`, `proc`, `time`, `task`, `regex`, `hash`, `mem`, `crypto` and the rest of std.use.1) gets `the standard module ... is not imported` errors | #2758, fix in review | `use ui as myui` |

New std module names are safe: your own modules, types, functions, constants and locals with those names still win. That includes `pick/` (clove), `image/` (garlic-press) and `html/` (garlic). An earlier copy of this list warned about them; reading the code for #2758 showed that bug only hits the built-in names. Not compiled, so confirm on the new pin.

## B. Compiles, behaves differently

| What | Source | Update |
|---|---|---|
| `print(j)`, `"{j}"`, `j.to_str()` on a `Json` give JSON text, not the variant dump | ADR 1183 | update expected output; match on the `Json` value instead of its text |
| `s.to_float()` now accepts `+1`, `.5`, `-.5`, `5.`, `1.e2`; these were `none` | ADR 1443 | if you used `none` to reject them, test the text first. **garlic** has several call sites |
| `parse_json` refuses nesting over 512 | ADR 1302 | `parse_json_with` with a higher limit |
| A lone `-` in JSON reports position 1, was 0 | std-json spec | update expected output |
| A trap inside `with m as mut x` poisons the mutex (old value used to be kept); later `get`/`lock`/`with` trap. `with` changes the value in place | ADR 1515 | `m.set(v)` to recover. **garlic** uses `with` |
| A trap in a task whose function returns `T ! E` is now a `Trapped` failure from `wait()`, not the end of the program. An `else` around `wait()` now catches traps | ADR 1473 | match `Trapped` if it should still be fatal |
| `std.file` handles hold an open descriptor: renaming or removing the file no longer changes what the handle reads or writes; read after `close` fails | ADR 1341 | close and reopen to follow a new file |
| `fs.glob("x/")` matches directories only; a `*` part now goes through links to directories | ADR 1362 | filter if you relied on either |
| YAML and TOML readers read `.inf`/`.nan` and `inf`/`nan` as numbers | ADR 1257 | quote them to keep text |
| Static file serving percent-decodes path segments | ADR 1367 | a file name with `%` is requested as `%25` |
| HTTP client sends `Accept-Encoding: gzip, deflate, br, zstd` and decodes all four; `net.open` offers HTTP/2; `connect_tls` follows `HTTPS_PROXY`; cookie same-site uses the Public Suffix List; host names are lowercased before lookup | std.net.26, .90; ADRs 1367, 1377, 1404 | set your own `Accept-Encoding`, or `AIL_HTTP2=0`, or `NO_PROXY` |
| Programs that listen get the low-pause collector automatically; the heap size rule changed, so memory use and timing differ | ADRs 1187, 1541, 1560 | `--gc default` or `gc default` in `ail.pkg`; `AIL_GC_BOUND=1` bounds the heap; check RSS |

## C. Tools and scripts (program unchanged, your checks may fail)

| What | Source | Update |
|---|---|---|
| `ail check` now runs tests and exits 1 if one fails; tests using fs, net, env, clock etc. run every time | ADR 1190 | `--no-tests` or `AIL_CHECK_TESTS=0` in scripts such as `tools/check.sh` |
| `ail check`, `build`, `run`, `test` write more certain fixes into your source (keyword used as a name, public error set, and others) | ADRs 1175, 1203, 1211, 1356 | `AIL_FIX=0` in CI, and review the diff |
| New warnings: `x ^ 2` (expr.bit.3) and `e else a + b` (expr.prec.1). Warnings in std files are hidden | ADRs 1205, 1211, 1308 | parenthesise, or use `x * x`; only matters if you treat output as a golden |

New std modules added after 0.2.0 are experimental and may change in a minor release (ADR 1305). That covers `std.kit`, `std.gpu`, `std.image` and others.
