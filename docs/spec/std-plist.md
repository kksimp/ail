# Standard library: plist

Chapter key: `std.plist`

> **Status:** Drafted (ADR 1654). Reading is built; writing is not.

`use std.plist` reads Apple property lists, the settings and metadata files of macOS
(`~/Library/Preferences/*.plist`, `Info.plist`), as `Json`.

**std.plist.1** — `parse(data bytes) Json ! PlistError` reads a binary list
(`bplist00`) or, when `data` does not start with that, UTF-8 XML (std.plist.2);
`parse_binary` reads only the binary form. Values become `Json`: a dictionary an
object (keys in file order), an array or set an array, a string a string (ASCII, or
UTF-16 big-endian with lone surrogates as U+FFFD), an integer or real a number (also a
16-byte integer, which is how an unsigned number past 2^63 is written), true and false booleans, a date its seconds since
2001-01-01 UTC as a number, data its base64 text, a UID its number. A trailer, offset,
reference or length outside the file, a non-string dictionary key, an unknown object
type or nesting past 512 levels (a cycle) fails with `PlistError` and its `why`. An
object is read once for each reference to it, so a binary list whose shared objects
expand past 4,000,000 values more than it has bytes (a string or data counts one for
each 16 bytes of it) fails the same way. *(ADR 1654)*

**std.plist.2** — `parse_xml(text str) Json ! PlistError` reads the XML form, as
`defaults export` and Xcode write it: the `DOCTYPE` is dropped, the root is `<plist>`
with one value, and `dict`, `array`, `string`, `integer`, `real`, `true`, `false`,
`date` (its text) and `data` (its base64 text, whitespace removed) map as in
std.plist.1. An `integer` is decimal with an optional sign, or `0x` and hex digits. A `dict` key without a value, a non-`key` where a key goes, a bad number
or an unknown element fails with `PlistError`. *(ADR 1654)*

```ail rules=std.plist.1,std.plist.2
use std.plist

fn main()
    j := plist.parse(b"<plist version=\"1.0\"><dict><key>n</key><integer>3</integer></dict></plist>") else err
        print(err.why)
        return
    print(j.to_text())                     # {"n":3}
```

## Rejected alternatives

- **Running `defaults export` or `plutil`**: macOS only, a process per read, and the
  program that wanted to be all AIL runs another one.
- **A `Value` enum of its own**: `Json` already has every shape a property list needs
  but dates and data; a date as a number and data as base64 keep `j.str("key")` and the
  JSON tools working, and a caller that needs bytes decodes the base64.
