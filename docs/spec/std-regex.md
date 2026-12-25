# Standard library: `std.regex`

Chapter key: `std`

> **Status:** Drafted. Specified and implemented in the bootstrap (ADRs
> 0438–0441). The Unicode classes are a documented subset (`std.regex.10`).

Regular expressions for text in AIL programs. The engine runs in time
proportional to the pattern times the text, so no pattern is a denial of
service (`std.regex.4`). The syntax is the RE2 subset below. Backreferences
and lookaround are not in it, and say so with their own rule
(`std.regex.21`).

## The module

**std.regex.1** — `use std.regex` provides `compile`, `is_match`, `find`,
`find_all`, `group_all`, `captures`, `replace`, `replace_first`, `split` and `escape`, and
the types `Regex`, `Match`, `Captures` and `RegexError`. Every function is
pure (`eff.infer.1`): it has no effects and needs no capability. The
functions take the `Regex` first: `regex.find(re, text)`. *(ADR 0440)*

**std.regex.2** — `compile(pat str) Regex ! RegexError` checks `pat` and
returns a `Regex`, which holds the pattern as its field `pat`. A pattern
that does not compile fails with a `RegexError` (`std.regex.11`–`22`). A
`Regex` is a value: copies are free, because the interpreter keeps the
compiled program by pattern text. Making a `Regex` by hand
(`regex.Regex(pat: "(")`) with a pattern that does not compile traps at its
first use. *(ADR 0440)*

**std.regex.3** — The pattern syntax is the following; everything else is a
compile-time error of a kind below. `.` is any character but `\n` (`(?s)`
makes it any); a literal character matches itself; `\` before any
punctuation character makes it a literal. Classes: `[abc]`, `[^abc]`,
`[a-z]`, `[[:alpha:]]` and `[[:^alpha:]]`, with `\d \w \s \D \W \S \pL \p{Name}
\PL` inside (`]` first in a class is a literal). Escapes: `\n \t \r \f \v \a`
and `\x41`, `\x{263A}`. Anchors: `^ $` (start and end of the text, or of a
line under `(?m)`), `\A`, `\z`, `\b`, `\B`. Repetition: `* + ?` and
`{n}`, `{n,}`, `{n,m}` with a count of at most 1000, each with a lazy form
that ends in `?`. A `{` that does not start a valid count is a literal.
Alternation `|`; groups `(...)`, `(?:...)`, `(?P<name>...)` and
`(?<name>...)`; flags `(?i)`, `(?s)`, `(?m)`, `(?l)` and their negations, alone
(until the end of the group) or as `(?i:...)`. A pattern that compiles to
more than 50 000 instructions, nests groups more than 200 deep, has more than
1000 capture groups, or has two or more groups whose count (with group 0) times
the instructions is more than 1 000 000, is too large. *(ADR 0439)*

**std.regex.4** — A match is the leftmost one. Among matches that start at
the same place, the one the pattern prefers wins: alternatives left to right,
greedy repetition before lazy. This is the choice a backtracking engine
makes, and it is found without backtracking, in time proportional to the
pattern size times the text length. A repetition never runs an iteration that
adds nothing: where a loop would re-enter at the position where its previous
iteration began, that thread stops, so `(a*)*` on `b` matches the empty
string with group 1 not taking part. *(ADR 0438)*

**std.regex.5** — A `Match` has `start` and `end`, the 0-based character
offsets of the half-open span (the same unit as `str.len`, `json.err.1` and
`text[i]`), and `text`, the matched substring. `find(re, text) Match?` is the
first match and `none` when there is none. `is_match(re, text) bool` says
whether there is one. *(ADR 0440)*

**std.regex.6** — `find_all(re, text) List[Match]` is every match, left to
right. After a match the search continues where it ended; after an empty match
it continues one character later. An empty match that begins where the
previous match ended is not reported. No two matches overlap. `a*` on
`baaac` has the matches at 0–0, 1–4 and 5–5. *(ADR 0441)*

**std.regex.7** — `replace(re, text, rep) str` replaces every match from
`find_all` (`std.regex.6`) with `rep`, and `replace_first` only the first.
In `rep`, `$name`, `${name}`, `$1` and `${1}` stand for a group's text, with
`$0` the whole match; a group that took no part gives the empty string; `$$`
is a `$`; a `$` followed by nothing else is a literal `$`. `$name` takes the
longest run of letters, digits and `_`, so write `${1}x`, not `$1x`. Naming a
group the pattern does not have traps. *(ADR 0441)*

**std.regex.8** — `split(re, text) List[str]` is the text between the matches
of `find_all`. A match that is empty at the start of the text, or ends there,
gives no piece; the text after the last match is a piece unless the last match
is empty and at the end. No match gives the whole text. `,` splits `a,b,` into
`a`, `b` and the empty string; the empty pattern splits `abc` into `a`, `b`
and `c`. *(ADR 0441)*

**std.regex.9** — `captures(re, text) Captures?` is the first match with its
groups: `start`, `end`, `groups`, a `List[str?]` in which element 0 is the
whole match and element `i` is group `i` counted by its opening parenthesis
(`none` when it took no part), and `named`, a `Map[str, str]` of the named
groups that took part. *(ADR 0440)*

**std.regex.10** — Flags: `i` ignores case by Unicode's simple case folding
(one character to one character, so `σ`, `ς` and `Σ` match each other, and `ß`
does not match `ss`); `s` lets `.` match `\n`; `m` makes `^` and `$`
match at lines. `\d`, `\w`, `\s`, `\b` and the `[[:name:]]` classes are
ASCII, as in RE2. `\p{Name}` and `\P{Name}` (also `\pL`, `\p{^L}`) take a
Unicode class from this list: `L Lu Ll N Nd P S Z Zs Cc`, the long names
`Letter Uppercase_Letter Lowercase_Letter Number Decimal_Number Punctuation
Symbol Separator Alphabetic White_Space Any`, and the scripts `Latin Greek
Cyrillic Han Hiragana Katakana Hangul Arabic Hebrew Thai Devanagari`. The
bootstrap builds these from the character properties of its standard library
and fixed ranges, so a few rarely used characters may be classed differently
than in the Unicode tables; any other name is `bad_class` (`std.regex.18`).
`escape(s str) str` puts a `\` before every character that is special in a
pattern. *(ADR 0439)*

```ail rules=std.regex.1,std.regex.2,std.regex.5,std.regex.7,std.regex.8
use std.regex

fn main()
    date := regex.compile(r"(?P<y>\d{4})-(?P<m>\d\d)") else return
    print(regex.find(date, "on 2026-10-20"))                # regex.Match(start: 3, end: 10, text: "2026-10")
    print(regex.replace(date, "2026-10", "$m/$y"))          # 10/2026
    sep := regex.compile(r",\s*") else return
    print(regex.split(sep, "a, b,c"))                       # ["a", "b", "c"]
```

## Errors

```ail rules=std.regex.3,std.regex.10
use std.regex

fn main()
    word := regex.compile(r"(?i)[[:alpha:]]+\d") else return
    print(regex.is_match(word, "ABC1"))    # true
    print(regex.is_match(word, "1"))       # false
    print(regex.escape("a.b"))             # a\.b
```

```ail rules=std.regex.4,std.regex.6,std.regex.9
use std.regex

fn main()
    star := regex.compile("a*") else return
    print(regex.find_all(star, "baaac").len())    # 3
    lazy := regex.compile("a+?") else return
    first := regex.find(lazy, "aaa") else return
    print(first.end)                              # 1
    alt := regex.compile("(a)|(b)") else return
    m := regex.captures(alt, "b") else return
    print(m.groups.len())                         # 3
    print(m.named.len())                          # 0
```

**std.regex.11** — `kind` is `UnclosedGroup` when a `(` has no `)`; `at` is
the `(`. Add the `)`, or write `\(` for a literal. *(ADR 0439)*

```ail rules=std.regex.11
use std.regex

fn main()
    _ := regex.compile(r"(ab") else err
        print(err.kind)
        return
```

**std.regex.12** — `kind` is `UnopenedGroup` when a `)` has no `(`; `at` is
the `)`. Remove it, or write `\)`. *(ADR 0439)*

```ail rules=std.regex.12
use std.regex

fn main()
    _ := regex.compile(r"ab)") else err
        print(err.kind)
        return
```

**std.regex.13** — `kind` is `UnclosedClass` when a `[` has no `]`; `at` is the
`[`. Add the `]`, or write `\[`. *(ADR 0439)*

```ail rules=std.regex.13
use std.regex

fn main()
    _ := regex.compile(r"[ab") else err
        print(err.kind)
        return
```

**std.regex.14** — `kind` is `BadEscape` for a `\` that does not start an
escape of `std.regex.3`: a trailing `\`, `\q` and other letters, `\x` without
hex digits, or a code that is not a character. Write `\\` for a backslash.
*(ADR 0439)*

```ail rules=std.regex.14
use std.regex

fn main()
    _ := regex.compile(r"a\q") else err
        print(err.kind)
        return
```

**std.regex.15** — `kind` is `BadRepeat` for a count above 1000, a count
whose lower bound is above its upper, or a repetition that follows another
(`a**`, `a{2}{3}`). Group the first with `(?:...)`. *(ADR 0439)*

```ail rules=std.regex.15
use std.regex

fn main()
    _ := regex.compile(r"a**") else err
        print(err.kind)
        return
```

**std.regex.16** — `kind` is `NothingToRepeat` for a `*`, `+` or `?` with no
expression before it, such as at the start of the pattern or after `|` or
`(`. *(ADR 0439)*

```ail rules=std.regex.16
use std.regex

fn main()
    _ := regex.compile(r"*a") else err
        print(err.kind)
        return
```

**std.regex.17** — `kind` is `BadRange` for a class range that runs backwards
(`[z-a]`) or ends in a set (`[a-\d]`). *(ADR 0439)*

```ail rules=std.regex.17
use std.regex

fn main()
    _ := regex.compile(r"[z-a]") else err
        print(err.kind)
        return
```

**std.regex.18** — `kind` is `BadClass` for a `[[:name:]]` or `\p{Name}` that
is not in the list of `std.regex.10`. The message lists the supported names.
*(ADR 0439)*

```ail rules=std.regex.18
use std.regex

fn main()
    _ := regex.compile(r"[[:nope:]]") else err
        print(err.kind)
        return
```

**std.regex.19** — `kind` is `BadGroupName` for a group name that is empty,
starts with a digit, has a character other than letters, digits and `_`, is
not closed by `>`, or is used by two groups. *(ADR 0439)*

```ail rules=std.regex.19
use std.regex

fn main()
    _ := regex.compile(r"(?P<1a>x)") else err
        print(err.kind)
        return
```

**std.regex.20** — `kind` is `BadFlag` for a flag other than `i`, `s`, `m` and
`l`. *(ADR 0439)*

```ail rules=std.regex.20
use std.regex

fn main()
    _ := regex.compile(r"(?x)a") else err
        print(err.kind)
        return
```

**std.regex.21** — `kind` is `Unsupported` for backreferences (`\1`,
`(?P=name)`) and lookaround (`(?=`, `(?!`, `(?<=`, `(?<!`). They cannot be
matched in time proportional to the text, which is `std.regex.4`'s promise.
Match the shape with groups and test the result in AIL instead. *(ADR 0438)*

```ail rules=std.regex.21
use std.regex

fn main()
    _ := regex.compile(r"(a)\1") else err
        print(err.kind)
        return
```

**std.regex.22** — `kind` is `TooLarge` for a pattern over the limits of
`std.regex.3`. Use smaller counts or fewer nested counted groups. *(ADR 0439)*

```ail rules=std.regex.22
use std.regex

fn main()
    _ := regex.compile(r"((a{100}){100}){100}") else err
        print(err.kind)
        return
```

**std.regex.23** — A `RegexError` has `pattern`, `at` (the 0-based character
offset in the pattern), `kind` (`enum RegexKind`, one variant per rule of
`std.regex.11`–`22`: `UnclosedGroup`, `UnopenedGroup`, `UnclosedClass`,
`BadEscape`, `BadRepeat`, `NothingToRepeat`, `BadRange`, `BadClass`,
`BadGroupName`, `BadFlag`, `Unsupported`, `TooLarge`), `rule` (the rule that
explains the kind) and `message`. *(ADR 0440, ADR 1068)*

```ail rules=std.regex.23
use std.regex

fn main()
    _ := regex.compile(r"(ab") else err
        print(err.rule)
        return
```
**std.regex.24** — `group_all(re, text, group int) List[str]` is the text of
group `group` in each match of `find_all` (`std.regex.6`), in the same order,
with `group` counted as in `std.regex.9` (`0` is the whole match). A group
that took no part in a match gives the empty string. `group` must name a group
the pattern has: a `group` below 0, or above the last group, traps. The
pattern `code=(\d+)` gives the digits of each `code=NNN`, with no prefix to
strip. *(ADR 0667)*

```ail tool=run,FILE expect="b" rules=std.regex.24
use std.regex

fn main()
    re := regex.compile(r"(\d)(\w)") else err
        print(err.kind)
        return
    print(regex.group_all(re, "1a 2b", 2))
```

**std.regex.25** — The functions that take a regex first are also methods of
`regex.Regex`: `re.is_match(text)`, `re.find(text)`, `re.find_all(text)`,
`re.captures(text)`, `re.replace(text, with)`, `re.replace_first(text, with)`
and `re.split(text)` mean `regex.NAME(re, ...)` and give the same result.
Another method name is an error. *(ADR 0749)*

**std.regex.26** — `regex.escape(s str) str` returns `s` with a `\` before every
character that is special in a pattern, so the result, used as a pattern, matches
`s` as plain text. *(ADR 0439)*

```ail rules=std.regex.26
use std.regex

fn main()
    print(regex.escape("a.b"))   # a\.b
```
```ail rules=std.regex.25
use std.regex

fn main() !
    re := regex.compile(r"(\d+)-(\d+)")?
    print(re.is_match("call 12-34"))        # true
    print(re.replace("1-2", "$2-$1"))       # 2-1
```

**std.regex.27** — A pattern whose every match must begin with the same literal of two or more characters
(`error: (\d+)`; not under `(?i)`, not after a `^`, a class, a branch or a repetition of its first character) is
searched by scanning for that literal first. The matches and groups are the ones of `std.regex.4`; only the time
changes. *(ADR 1263)*

**std.regex.28** — *(experimental)* `re.captures_at(text, from int)` is `re.captures(text)` for the first match that starts at character
`from` or later, as a `Captures?`; `re.find_at(text, from)` is the same for `find`, as a `Match?`. Positions
count from the start of `text`, not from `from`, and the whole text stays in view: `^` matches only at 0, and `\b` and the
other assertions see the characters before `from`, so a tokenizer reads on from where its last match ended, as a JavaScript
`lastIndex` does, with no `text.slice(from)` to copy. A `from` outside `0..=text.len()` gives `none`. Each is also a function with the regex first, as
`std.regex.25` says. Each call reads the text once; a loop over a long text that must not
read it again takes `find_all`. *(ADR 1374)*

**std.regex.29** — *(experimental)* `re.find_at(text, from)` is `re.find(text)` from character `from`, as std.regex.28 says for
`captures_at`: a `Match?` whose positions count from the start of `text`. *(ADR 1374)*

```ail rules=std.regex.28,std.regex.29
use std.regex

fn main() !
    re := regex.compile(r"\d+")?
    text := "ab12cd34"
    print(re.find_at(text, 4))                  # regex.Match(start: 6, end: 8, text: "34")
    c := re.captures_at(text, 3) else return
    print("{c.start} {c.end}")                  # 3 4
    print(re.find_at(text, 8))                  # none
    print(re.find_at(text, 99))                 # none
    print(regex.compile(r"^a")?.find_at(text, 1))  # none: `^` is the start of the text
```

**std.regex.30** — *(experimental)* The flag `l` (`(?l)`) widens the line terminators from `\n` to the set of
JavaScript: `\n`, `\r`, U+2028 and U+2029. Under `(?ml)` `^` matches at the start of the text and after any of them, and
`$` at the end of the text and before any of them; without `s`, `.` under `(?l)` takes none of them. `\r\n` counts as two
terminators, as in JavaScript. Without `l` only `\n` ends a line, as std.regex.10 says. The flag is off by default, so no
existing pattern changes. *(ADR 1422)*

```ail rules=std.regex.30
use std.regex

fn main() !
    text := "a\rb\nc"
    print(regex.compile(r"(?m)^b")?.is_match(text))   # false: only \n ends a line
    print(regex.compile(r"(?ml)^b")?.is_match(text))  # true
    print(regex.compile(r"(?l)a.b")?.is_match(text))  # false: `.` stops at \r
```

```ail rules=std.regex.27
use std.regex

fn main()
    re := regex.compile(r"ab(c+)d") else return
    print(regex.find(re, "ab abc abccd"))    # regex.Match(start: 7, end: 12, text: "abccd")
    print(regex.is_match(re, "abab"))        # false
```

**std.regex.31** — *(experimental)* `re.captures_all(text)` is every match of `find_all` (std.regex.6) with its groups: a
`List[Captures]`, left to right, none overlapping, each as `captures` gives it for that match, with positions counted
from the start of `text`. The text is read once, whatever the number of matches; a program that needs the groups
of every match takes this in place of `find_all` followed by `captures` on each match's text, which reads every
match twice and loses the positions. It is also a function with the regex first, as `std.regex.25` says. *(ADR 1743)*

```ail rules=std.regex.31
use std.regex

fn main() !
    re := regex.compile(r"(?P<key>[a-z]+)=(\d+)?")?
    for c in re.captures_all("a=1, bc=, d=22")
        print("{c.start} {c.end} {c.named["key"]} {c.groups[2] else "-"}")
    # 0 3 a 1
    # 5 8 bc -
    # 10 14 d 22
    print(re.captures_all("none here").len())   # 0
```
