# 1387. List tail moves in blocks, `BigInt` bit operations, `line_segments_web`, mixer lane operations

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library, speed
- **Spec rules:** std.bigint.11, std.bigint.12, std.unicode.19, std.lane.14, std.lane.15, std.lane.16
- **Issues:** ail#1808, ail#1811, ail#1839, ail#1816; ail#1837 fixed; ail#1809 examined (below)

## Decision

- **List moves (ail#1808).** `remove_at` and `insert` move a list's tail with one block move (`copy_list` downwards, a new `copy_back` upwards) and a slice `xs[a..b]` copies with `copy_list` (64 bytes a round from 256 bytes), where they moved one element per call. No rule: the results are the same. The test compares both against loops over every element size and across the copy strides.
- **`BigInt` bit operations (ail#1811, std.bigint.11-12).** `bit_and`, `bit_or`, `bit_xor`, `bit_not`, `shl`, `shr`, on the infinite two's complement form; `shr` is floor division by a power of two. The names follow `int` (`bit_and`...), because `and`, `or` and `not` are keywords, so the issue's `a.and(b)` cannot be a method name. The limbs stay decimal (a change to binary limbs would touch every operation and `to_text`); a bit operation converts to 32-bit words and back, one pass each, and two values that fit an `int` skip the conversion. Checked against Python's integers.
- **`unicode.line_segments_web` (ail#1839, std.unicode.19).** A separate function with the tailoring browsers use: no break after an SY character before a letter or digit. `line_segments` keeps following UAX #14 exactly, so its conformance tests stay what they are. Only the slash tailoring is made; the issue's "other common ICU tailorings" are not named, and adding unspecified ones would be guesswork.
- **Mixer lanes (ail#1816, std.lane.14-16).** `I16x16` and `I32x8` get list loads and stores (`load_ints`, `store_ints`, `load_u8`, `store_u8`), `mulhi`, `mulhrs`, `wrapping_sub`, `sat_sub`, `wrapping_mul`. They are AIL definitions like every `std.lane` body and are correct now. The speed the issue wants needs the backend to lower them to `vpmulhw`, `pmaddwd`, `smull` and `sqdmulh`; that is a follow-up in the code generator (ADR 1332), not part of this change.

## Examined, no change

- **ail#1809 (`net.Options.data`).** `data` is already sent: `net.request` takes it when it is not empty (std.net.16) on HTTP/1.1 and HTTP/2, and a local server received the four bytes `ff fe 00 80`. The header comment of `net_http.ail` still said it was not built; the comment is corrected.
- **ail#1837 (`file.append` on a write-only file or `/dev/stdout`).** Two faults, found as a non-root user on a mode-0200 file on Linux. First, `fs.metadata` opened the path for reading to `fstat` it, so a path that can be written but not read failed with a permission error; it now uses `stat` (Linux, macOS) and no open. Second, when `?` left a function with a live `unique` local, the release (here `Writer.drop`, which runs a fallible `flush`) ran over the pending error and lost it, so the caller's `else` did not run and the caller used a null writer. A failing `?`, `return` of a failing call and `return` of an error now set the pending error aside while the open blocks' `defer`s and releases run, and restore it after (`drop_keeps_err` test). Windows still opens for `fstat`.

## Rejected alternatives

- **Binary limbs for `BigInt`:** faster bit operations, but every operation and the text conversion change; the issue's cost came from emulating with division, which this removes.
- **Making the web tailoring the default of `line_segments`:** it would break the UAX #14 conformance of an experimental function other code may rely on.
- **`List[i16]` loads for lanes:** a list of that element type is not a native list kind; `List[int]` and `List[u8]` are.

## Amendment 2026-11-30: the vector forms ([ADR 1403](1403-lane-mixer-vector-forms.md))

The code generator follow-up above is done for `mulhi`, `wrapping_sub`, `sat_sub` (`I16x16`), `wrapping_mul` and the `List[u8]` loads and stores.
