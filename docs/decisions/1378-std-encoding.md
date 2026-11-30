# 1378. `std.encoding`: the WHATWG legacy text encodings

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.encoding.1-12](../spec/std-encoding.md)
- **Issue:** #1748

## Context

The standard library decodes UTF-8 only. A browser written in AIL reads UTF-8 and windows-1252, so pages in Shift_JIS,
EUC-JP, GBK, Big5, EUC-KR, ISO-8859-x and the Cyrillic and Central European Windows code pages show as mojibake, and
mail and old files have the same trouble. What a browser must do is fixed by the WHATWG Encoding Standard: the label
table, every decoder and encoder byte for byte, and the data of each index.

## Decision

A module `std.encoding`, in AIL, that follows the Standard:

- `name(label)`, `decode(data, label)`, `encode(s, label)` and a streaming `decoder(label)` with `push` and `finish`
  (`std.encoding.1-4`). An unknown label is `none`; bad bytes are `U+FFFD`; a character with no byte is `&#N;`.
- The Standard's decoders for UTF-8, UTF-16LE and BE, the 28 single-byte encodings, GBK and gb18030, Big5, EUC-JP,
  Shift_JIS, EUC-KR, `x-user-defined` and `replacement` (`std.encoding.5-11`), with its error recovery (the byte that
  broke a sequence is read again) and the byte order mark deciding the encoding.
- The Standard's encoders for all of those but the UTF-16 ones (`std.encoding.9`).
- **The data is the Standard's own** (`indexes.json` and `encodings.json` from encoding.spec.whatwg.org), turned into
  `std/encoding/tables.ail` by `tools/encoding/gen.py`: three bytes a pointer, base64, about 350 KB of source. The
  Encoding Standard is CC0, so the data may be included under the Apache licence.
- ISO-2022-JP is a known label that is not decoded yet (`std.encoding.12`): its decoder is a state machine with its own
  tables, and the other encodings cover the pages and mail the issue names.

## Consequences

- Checked against Python's codecs on 186,362 byte sequences (every one- and two-byte input of each multi-byte
  encoding, samples of three- and four-byte ones, all single bytes of the single-byte ones, random UTF-8 and UTF-16):
  every difference is one where Python is not the Standard, and each was read: `koi8-u` 0xAE and 0xBE; GBK and gb18030
  user-defined characters Python maps to its own private use area (`A3A0`, `A6D9`..); `big5` characters Python's
  HKSCS table maps differently (`A145`, `A14E`..); `euc-jp` characters where Python follows JIS X 0208 and the Standard
  CP932 (`A1C1`, `A1C2`, `A1DD`, `A1F1`); `shift_jis` bytes A0, FD, FE and FF, which Python gives a private-use character
  and the Standard an error, and `80` followed by a byte. Everything else (all 27 single-byte encodings, EUC-KR, UTF-8
  and UTF-16) is equal.
- Encoding and decoding again gives the same text for every character each encoding can write (single-byte, gb18030,
  EUC-KR whole tables; GBK, Big5, EUC-JP and Shift_JIS on the characters their encoders write, which exclude by design
  the pointers the Standard leaves out), and what the encoders write decodes under Python's codec to the same text for
  Shift_JIS, EUC-KR and the single-byte tables.
- `tests/cases/std_encoding.ail` holds sentences in thirteen encodings made by Python's codecs, Python's replacement
  cases, the Standard's own cases (BOM, gb18030 four-byte, `x-user-defined`, 0x80) and the streaming decoder.
- A call loads its tables: decoding in a loop costs about a millisecond of table decoding per call for Big5, EUC-KR
  and gb18030. A program that decodes many small pieces uses a `Decoder`, which loads them once.
- The module is experimental in 0.3 (ADR 1305).

## Rejected alternatives

- **Python's codecs as the source of the tables:** they differ from the Standard in the places above, and a browser
  has to match other browsers.
- **Tables as code point lists in AIL source:** a list literal of 88,000 integers is far slower to compile than base64
  text read once.
- **Decoding ISO-8859-1 as Latin-1:** the Standard decodes the label as windows-1252, as every browser does.
- **UTF-16 encoders:** the Standard has none for `encode`; UTF-8 is what a form sends.
