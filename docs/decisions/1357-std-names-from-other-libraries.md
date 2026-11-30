# 1357. Other libraries' names for standard functions; `Json.pretty`

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library, 22 Tools
- **Spec rules:** [std.use.2, std.log.6](../spec/17-std.md), [json.print.4, json.prelude.1](../spec/std-json.md), [fix.auto.1](../spec/22-tools.md)

## Context

A survey before 0.3 compared the standard modules with reference tools (`urllib`, node-semver, GNU `diff` and `patch`,
Python's `statistics`, `decimal`, `csv`, `datetime` and croniter) and found no wrong results. What it found is that an
agent's first guess at a name fails with help that does not lead to the right one:

- `yaml.load(text)` listed twelve items of `std.yaml` in alphabetical order, private helpers included
  (`yaml.all_digits`, `yaml.block_lines`); the two functions an agent needs, `parse` and `write`, were not among them.
- `fs.mkdir`, `fs.read_file`, `fs.delete`, `path.basename`, `hash.md5`, `os.getenv`, `time.sleep`, `random.choice` and
  `fs.is_dir` got the module's whole function list, or a near name that was wrong (`fs.move`: "did you mean `fs.mode`?").
- `json.loads`, `math.sqrt`, `base64.encode` got "unknown name" and the list of standard modules.
- `Json` had no indented text form, and a `Logger` had `info_kv` and `err_kv` but not `debug_kv` and `warn_kv`.

## Decision

1. A table of other libraries' names (`compiler/check/stdnames.ail`), read by `std_guess` for the built-in modules and
   unknown heads (`std.use.2`, `expr.name.1`) and by the resolver for standard modules written in AIL (`mod.use.2`).
   An entry is one of two kinds:
   - **A rename**, when the AIL function takes the same arguments in the same order and unit: `fs.mkdir` is
     `fs.make_dir`, `fs.read_file` is `fs.read_text`, `os.getenv` is `env.get`, `json.loads` is `parse_json`,
     `yaml.load` is `yaml.parse`, `uuid.uuid4` is `uuid.v4`, `log.error` is `log.err`. Its fix is certain (`fix.auto.1`),
     as `random.randint` already was ([ADR 0648](0648-round-two-fix-rules-and-the-corpus-target.md)).
   - **A hint**, when the shape or the unit differs: `time.sleep` (seconds elsewhere, `sleep_ms` here), `fs.is_dir`
     (`fs.metadata(path)?.is_dir`), `random.choice`, `regex.sub` (argument order), `math.sqrt(x)` (`x.sqrt()`),
     `path.relpath` (argument order), `stats.quantile` (0 to 100, not a fraction). Nothing is rewritten.
2. The help of `mod.use.2` for a standard module lists only its `pub` items, functions before types. A program's own
   modules keep listing every item, since a private one there gets the `pub` fix of `mod.vis.1`.
3. `Json.pretty(indent int) str` (`json.print.4`), a prelude method beside `to_text`: the text of Python's
   `json.dumps(v, indent=n, ensure_ascii=False)` and, for 2 and 4, of JavaScript's `JSON.stringify(v, null, n)`.
4. `Logger.debug_kv` and `Logger.warn_kv`, so a `Logger` has the four `_kv` forms the module's functions have.
5. The same table names `Json` methods by another library's word (`expr.name.1`): `j.as_list()` is `j.as_arr()`,
   `j.as_dict()` is `j.as_obj()`, `j.dumps()` and `j.stringify()` are `j.to_text()` (renames); `j.keys()` and
   `j.is_null()` get a hint. `j["key"]` (`type.coll.4`) gets help naming `j.get(key)` and `j.at(i)`.
6. A prelude name written only inside a string's `{...}` counts as a mention (`json.prelude.1`):
   `print("{Json.Str(s).to_text()}")` in a program that names `Json` nowhere else was an unknown name.

## Consequences

- A first draft that uses a rename compiles: `ail check` writes the AIL name and says so (`fix.auto.2`).
- The table is data: a new entry is one `match` arm. A rename must keep the arguments and the unit, or it is a hint.
- No checker rule, lowering or runtime code changed, and no function was added to a built-in module.
- A second survey (regex against Go's RE2 engine on 4,000 random patterns, digests, HMAC, DEFLATE, gzip and zlib
  against Python on 8,336 cases, Unicode normalization and case mapping on 140,000 strings, `proc.run` and the HTTP
  client against scripted edge cases) found no wrong result; the one difference in `fs.glob` is [ADR 1362](1362-glob-trailing-slash-and-links.md).

## Rejected alternatives

- **Add the guessed names as aliases** (`fs.mkdir` beside `fs.make_dir`): two names for one function cost every
  reader a lookup, and the certain fix gives the same first-draft result with one name in the library.
- **Add `fs.is_dir`, `fs.is_file`, `fs.size` and `random.choice` as built-in functions now:** each needs a checker
  row, an effects row, lowering, record and replay support and runtime code on three systems. They are the most
  wanted of the missing functions and are listed as an open question for after 0.3; the hint covers them until then.
- **A certain fix for `time.sleep(n)`:** the other libraries take seconds, so `time.sleep_ms(n)` would compile and
  sleep a thousandth of the time meant. The same holds for `regex.sub` and `path.relpath` (argument order).
- **`j.to_text(indent)` with a default:** `to_text()` is the compact form everywhere in the spec and the corpus; a
  second meaning on the same name is harder to find than `pretty`, the word agents search for.
- **Listing every item of a standard module in the help:** a module's private helpers cannot be called, and with
  them the list was cut before it reached the functions.
- **Sorting keys or escaping non-ASCII in `pretty`:** `to_text` does neither, and the two forms must parse to the
  same value in the same member order.
