# 1580. Text and bytes without the copies in between

- **Status:** Accepted
- **Date:** 2026-12-16
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); beat-C slice S2 (JSON)
- **Topic:** native code generation (ADR 0823 feature files)
- **Spec rules:** none new; keeps [type.bytes.4, 7, 10, 11, 18](../spec/04-types.md)

## Context

`s.to_bytes()`, `b[a..b].to_str()` and `bytes.from_list(xs).to_str()` each copied their whole input, and the JSON
parser and writer in the prelude did all three on every string. On the S0 benchmarks (`tools/bench/std`) JSON was
7.8x C and 1.9x Rust, and `copy_bytes`, `alloc_str` and `bytes_slice` were a quarter of the profile. A `str` and a
`bytes` have the same layout (`+0` byte length, `+16` the data) and both are immutable.

## Decision

A MIR pass, `compiler/mir/strbytes.ail` (`str_bytes`, run before `slice_views` in `inline.ail`), rewrites:

- `v := s.to_bytes()` whose every use reads only through the shared layout (`len`, `b[i]` and its inlined
  `str_addr`, `b[a..b]`, `xs.push_bytes(v)`, `v.to_str()`): the uses read `s`, and the call and its copy go;
- `b[a..b].to_str()` whose slice has no other use: `rt.bytes_str_slice(b, a, b)`, one copy;
- `bytes.from_list(xs).to_str()` whose bytes have no other use: `rt.bytes_str_list(xs)`, one copy.

Bounds checks stay where they were; the result (`str?`, none when not UTF-8) is unchanged. The fused runtime functions
(`compiler/rt/native/bytes_str.ail`) are queued for lowering wherever `rt.bytes_to_str` is (ADR 1543).
`AIL_OPT_OFF=strbytes` turns the pass off. The prelude's JSON writer now fills one `List[u8]`.

## Consequences

- JSON (cloud x86-64): json_big 7.9x to 4.8x C, 1.9x to 1.1-1.25x Rust, 509 to 331 MB; json_parse at Rust.
- Any program with these shapes gains; `tests/cases/str_bytes_views` checks the results against the copies.
- A future layout change for short strings (beat-C S11) must keep `str` and `bytes` alike or narrow this pass.

## Rejected alternatives

- **`to_bytes` returns its string everywhere.** No copy at all, but a `bytes` stored in a field or passed on would be a
  string object with a character count at `+8`; any reader of `+8` on `bytes` would break silently. The pass only
  rewrites uses it can see.
- **New std methods (`xs.push_str`, `s.byte_slice`).** Surface change, and programs written the card's way would not
  gain.
- **The JSON parser and writer in the runtime.** The runtime would have to hard-code the prelude enum's layout.
