# XXXX. `Json.with_opt` and `Json.strs`

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 17 — Standard library; JSON
- **Spec rules:** `json.query.7`; amends `json.prelude.1` ([std-json.md](../spec/std-json.md))

## Context

A program that writes its own file format by hand from structs with optional fields needs to
leave a missing optional out, not write `null`: that is what Swift's `JSONEncoder`, serde and
Go's `omitempty` do, and what older readers of the format expect. `j.set` takes a `Json`, and an
optional has no methods until it is unwrapped, so each optional field took three lines
(`if x := v` / `o.set(...)`). The Lyric Studio port to AIL (kksimp/music) wrote a builder for
this (`studio/src/jsonx`), along with a reader for a list of strings. Kaleb asked that helpers
the port writes that other programs would want go to std.

## Decision

1. `j.with_opt[T ToJson](key str, value T?) Json` returns a copy: member `key` is set as
   `set` sets it when `value` is present, and every member `key` is removed when it is
   `none`. Calls chain: `Json.Obj(...).with_opt("bpm", t.bpm).with_opt("key", t.key)`.
2. `j.strs(key str) List[str]?` gives the string items of an array member, skipping other
   items; `none` when the member is missing or not an array. It reads a tag or name list
   whatever else a file holds.
3. `with_opt` lives in the prelude's `ToJson` part and the loader reads that part when a
   program names `with_opt` (json.prelude.1); `strs` is in the `Json` part.

## Rejected alternatives

- **A `mut self` `set_opt`.** It would read like `set`, but a generic `mut self` method on an
  enum is miscompiled natively (kksimp/ail#2796: a segfault on `Json`). `with_opt` returns a
  copy, which works now. `set_opt` can be added once the bug is fixed.
- **`none` writes `null` (`json_of_opt`).** That is still what `to_json` of an optional does
  (json.derive.4). A writer that wants the member gone needs another name.
- **A separate object-builder type.** It would be a second way to build the same `Json`.
- **`strs` failing on a non-string item.** Readers of app files want what is there. A strict
  reader has `need_arr` and `need_str` (json.query.4).

## Consequences

Hand-written formats with optional fields take one line per field. `strs` is lenient by design;
its doc says so.
