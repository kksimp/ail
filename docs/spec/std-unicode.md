# Standard library: `std.unicode`

Chapter key: `std`

> **Status:** Drafted. Written in AIL (`std/unicode/unicode.ail`), ADR 1256.

Unicode text beyond single characters: the four normalization forms of
[UAX #15](https://www.unicode.org/reports/tr15/), case folding and caseless
matching (The Unicode Standard, section 3.13), mark stripping, extended
grapheme clusters and word segmentation
([UAX #29](https://www.unicode.org/reports/tr29/)), display width
([UAX #11](https://www.unicode.org/reports/tr11/)) and line breaking
([UAX #14](https://www.unicode.org/reports/tr14/)) and the bidirectional
algorithm ([UAX #9](https://www.unicode.org/reports/tr9/)). Every
function is pure (`eff.infer.1`) and total: any `str` is valid input and no
call fails or traps. The module is in scope without `use` (`std.use.4`).

`str` methods work on characters (code points, `type.str.1`); this module is
for the cases where that is not what a reader sees: `"é"` can be one
character or `e` and a combining accent, and `"🇫🇷"` is two characters but
one flag.

## Data

**std.unicode.1** — The tables come from one version of the Unicode
Character Database, which `version() str` returns (`"16.0.0"`). Details: [below](#more-on-stdunicode1). *(ADR 1256)*
`tests/cases/std_unicode_conformance.ail` and `tests/cases/std_unicode_segments.ail`
run the same files through the module (every line of the first, grapheme and
word files; every third line of the line break file). A code point that is unassigned in

```ail rules=std.unicode.1
fn main()
    print(unicode.version())    # 16.0.0
```

## Normalization

**std.unicode.2** — `nfd(s str) str` is `s` in Normalization Form D: each
character replaced by its full canonical decomposition, Hangul syllables
decomposed by arithmetic, then the canonical ordering algorithm applied (marks
of a lower combining class move before marks of a higher one, never across a
class-0 character). Details: [below](#more-on-stdunicode2). *(ADR 1256)*

```ail rules=std.unicode.2
fn main()
    print(unicode.nfd("\u{e9}").len())   # 2: e and U+0301
    print(unicode.nfkd("\u{fb01}"))      # fi
    print(unicode.nfkd("x\u{b2}"))       # x2
```

**std.unicode.3** — `nfc(s str) str` is Normalization Form C: `nfd(s)`
followed by canonical composition, which joins each starter with a later
character it is not blocked from into their primary composite (characters
excluded from composition, such as U+0958, stay decomposed). Details: [below](#more-on-stdunicode3). *(ADR 1256)*

```ail rules=std.unicode.3
fn main()
    print(unicode.nfc("e\u{301}") == "\u{e9}")       # true
    print(unicode.nfc("\u{1100}\u{1161}"))           # 가
    print(unicode.nfkc("\u{ff48}\u{ff45}\u{ff4c}\u{ff4c}\u{ff4f}"))   # hello
```

**std.unicode.4** — `is_nfc(s str) bool`, `is_nfd`, `is_nfkc` and `is_nfkd`
are whether `s` already equals its normal form: `is_nfc(s)` is
`nfc(s) == s`. *(ADR 1256)*

```ail rules=std.unicode.4
fn main()
    print(unicode.is_nfc("\u{e9}"))      # true
    print(unicode.is_nfd("\u{e9}"))      # false
    print(unicode.is_nfkc("\u{fb01}"))   # false
```

## Case

**std.unicode.5** — `casefold(s str) str` is `s` with full case folding: each
character replaced by its folding of status C or F in `CaseFolding.txt`
(`ß` to `ss`, `Σ` and `ς` to `σ`, `ǅ` to `ǆ`). Details: [below](#more-on-stdunicode5). *(ADR 1256)*

```ail rules=std.unicode.5
fn main()
    print(unicode.casefold("Stra\u{df}e"))      # strasse
    print(unicode.casefold("\u{3a3}\u{391}\u{3a3}"))   # σασ
```

**std.unicode.6** — `caseless_eq(a str, b str) bool` is the canonical
caseless match of Unicode section 3.13 (D145):
`nfd(casefold(nfd(a))) == nfd(casefold(nfd(b)))`. Details: [below](#more-on-stdunicode6). *(ADR 1256)*

```ail rules=std.unicode.6
fn main()
    print(unicode.caseless_eq("STRASSE", "stra\u{df}e"))   # true
    print(unicode.caseless_eq("\u{c5}", "a\u{30a}"))       # true
    print(unicode.caseless_eq("a", "b"))                   # false
```

## Marks

**std.unicode.7** — `strip_marks(s str) str` is `s` decomposed canonically,
without its nonspacing marks (general category Mn), then composed again
(NFC). Details: [below](#more-on-stdunicode7). *(ADR 1256)*

```ail rules=std.unicode.7
fn main()
    print(unicode.strip_marks("Cr\u{e8}me br\u{fb}l\u{e9}e"))   # Creme brulee
    print(unicode.strip_marks("K\u{f8}benhavn"))               # København
```

## Grapheme clusters

**std.unicode.8** — `graphemes(s str) List[str]` splits `s` into its extended
grapheme clusters by the rules GB3 to GB999 of UAX #29: a base character with
its combining marks, `\r\n`, a Hangul syllable written as jamo, an emoji with
its modifiers or `ZWJ` sequence, a pair of regional indicators (a flag), and
an Indic consonant cluster joined by a virama (GB9c) are each one cluster. Details: [below](#more-on-stdunicode8). *(ADR 1256)*

```ail rules=std.unicode.8
fn main()
    print(unicode.grapheme_count("e\u{301}x"))                        # 2
    print(unicode.grapheme_count("\u{1f1eb}\u{1f1f7}\u{1f1e9}\u{1f1ea}"))   # 2: two flags
    print(unicode.grapheme_count("\u{1f468}\u{200d}\u{1f469}\u{200d}\u{1f467}"))   # 1
    print(unicode.graphemes("\u{928}\u{92e}\u{938}\u{94d}\u{924}\u{947}").len())   # 3
    print(unicode.graphemes("ab").join("|"))                          # a|b
```

## General category

**std.unicode.20** — `category(c char) str` is the two-letter General_Category of `c` in `UnicodeData.txt`,
`"Cn"` if unassigned. The values are the categories of UAX #44 that a `char` can have:
`"Lu"`, `"Ll"`, `"Lt"`, `"Lm"`, `"Lo"`, `"Mn"`, `"Mc"`, `"Me"`, `"Nd"`, `"Nl"`, `"No"`, `"Pc"`, `"Pd"`, `"Ps"`,
`"Pe"`, `"Pi"`, `"Pf"`, `"Po"`, `"Sm"`, `"Sc"`, `"Sk"`, `"So"`, `"Zs"`, `"Zl"`, `"Zp"`, `"Cc"`, `"Cf"`, `"Co"` and
`"Cn"`. *(ADR 1497)*

**std.unicode.21** — `is_letter(c)`, `is_mark(c)`, `is_number(c)`, `is_punct(c)` and `is_symbol(c)` are true when
the category of `c` starts with `L`, `M`, `N`, `P` or `S`. They match the classes `\p{L}`, `\p{M}`, `\p{N}`, `\p{P}` and
`\p{S}` of regular expressions; `c.is_alpha()` is the Alphabetic property, which also holds some marks and `Nl`
numbers, `c.is_digit()` is ASCII only, and `is_number` holds `٣`, `²`, `½` and `①`. *(ADR 1497)*

```ail rules=std.unicode.20,std.unicode.21
fn main()
    print(unicode.category('A'))            # Lu
    print(unicode.category('\u{663}'))      # Nd: an Arabic-Indic three
    print(unicode.category('\u{BD}'))       # No: one half
    print(unicode.category('\u{301}'))      # Mn: a combining accent
    print(unicode.category('\u{378}'))      # Cn: not assigned
    print(unicode.is_letter('\u{E9}'))      # true
    print(unicode.is_number('\u{2460}'))    # true: a circled one
    print(unicode.is_punct('-'))            # true
    print(unicode.is_symbol('+'))           # true
    print(unicode.is_mark('a'))             # false
```

## Bidirectional text

**std.unicode.13** — `bidi_class(c char) str` is the Bidi_Class of `c` in the Unicode Bidirectional Algorithm
([UAX #9](https://www.unicode.org/reports/tr9/)): `"L"`, `"R"`, `"AL"`, `"EN"`, `"ES"`, `"ET"`, `"AN"`, `"CS"`,
`"NSM"`, `"BN"`, `"B"`, `"S"`, `"WS"`, `"ON"`, `"LRE"`, `"LRO"`, `"RLE"`, `"RLO"`, `"PDF"`, `"LRI"`, `"RLI"`,
`"FSI"` or `"PDI"`. Code points the version leaves unassigned have the class UAX #44 gives their block
(`"R"` in the Hebrew block, `"AL"` in the Arabic ones). *(ADR 1379)*

```ail rules=std.unicode.13
fn main()
    print(unicode.bidi_class('a'))          # L
    print(unicode.bidi_class('\u{5D0}'))    # R: a Hebrew letter
    print(unicode.bidi_class('\u{627}'))    # AL: an Arabic letter
    print(unicode.bidi_class('7'))          # EN
    print(unicode.bidi_class(' '))          # WS
```

**std.unicode.14** — `bidi_mirror(c char) char?` is the character that takes the place of `c` in a right-to-left
run (rule L4, `BidiMirroring.txt`): `(` gives `)`. It is `none` for a character with no mirror. Characters that
mirror by shape alone (`Bidi_Mirrored` without an entry) are `none` too. *(ADR 1379)*

```ail rules=std.unicode.14
fn main()
    print(unicode.bidi_mirror('(') else '?')    # )
    print(unicode.bidi_mirror('<') else '?')    # >
    print(unicode.bidi_mirror('a') else '?')    # ?
```

**std.unicode.15** — `bidi_direction(s str) BidiDir` is the base direction rules P2 and P3 give `s`: `Rtl` when
the first strong character of its first paragraph is `R` or `AL`, `Ltr` otherwise (also when there is none).
Text between an isolate initiator and its matching PDI is skipped. The type `BidiDir` has the variants `Ltr`,
`Rtl` and `Auto`, the last meaning "decide by P2 and P3". *(ADR 1379)*

```ail rules=std.unicode.15
fn main()
    print(unicode.bidi_direction("abc \u{5D0}") == unicode.BidiDir.Ltr)       # true
    print(unicode.bidi_direction("123 \u{5D0}\u{5D1}") == unicode.BidiDir.Rtl)   # true
    print(unicode.bidi_direction("") == unicode.BidiDir.Ltr)                   # true
```

**std.unicode.16** — `bidi_levels(s str, dir BidiDir) List[int]` is the resolved embedding level of each
character of `s`, which it takes as one line: paragraphs are split after each paragraph separator (rule P1),
the explicit embeddings, overrides and isolates (X1 to X8, at most 125 deep), the isolating run sequences
(X10), the weak and neutral rules (W1 to W7, N0 to N2, with paired brackets), the implicit levels (I1, I2) and the
trailing white space and separators (L1) are applied. A character that rule X9 removes (the embedding and
override controls, `PDF` and `BN`) gets level -1. The list has one entry per character of `s`. *(ADR 1379)*

```ail rules=std.unicode.16
fn main()
    s := "abc \u{5D0}\u{5D1}\u{5D2} 123"
    print(unicode.bidi_levels(s, unicode.BidiDir.Auto))    # [0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2]
    print(unicode.bidi_levels("\u{5D0}\u{202A}b", unicode.BidiDir.Ltr))    # [1, -1, 2]
```

**std.unicode.17** — `bidi_order(levels List[int]) List[int]` is the order the characters of one line appear in,
left to right, by rule L2: from the highest level down to the lowest odd one, each run at that level or above is
reversed. `levels` are those of `bidi_levels`; an entry of -1 is left out of the result. *(ADR 1379)*

```ail rules=std.unicode.17
fn main()
    levels := unicode.bidi_levels("a\u{5D0}\u{5D1}b", unicode.BidiDir.Rtl)
    print(unicode.bidi_order(levels))    # [3, 2, 1, 0]
```

**std.unicode.18** — `bidi_runs(s str, dir BidiDir) List[BidiRun]` is the maximal runs of characters of `s` with
one level, in logical order: each `BidiRun` has `start` and `end` (character indices, `end` excluded) and `level`.
A character that rule X9 removes joins the run around it and has none of its own. *(ADR 1379)*

```ail rules=std.unicode.18
fn main()
    for r in unicode.bidi_runs("abc \u{5D0}\u{5D1}\u{5D2} 123", unicode.BidiDir.Auto)
        print("{r.start}..{r.end} level {r.level}")    # 0..4 level 0, 4..8 level 1, 8..11 level 2
```

### `std.unicode` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on std.unicode.1

They are written by `tools/native/gen_unicode_text.py`, which checks them against the standard's conformance files (`NormalizationTest.txt`, `GraphemeBreakTest.txt`) before writing; `tests/cases/std_unicode_conformance.ail` runs the same files through the module. A code point that is unassigned in that version has no decomposition, no folding, combining class 0 and grapheme class Other.

#### More on std.unicode.2

`nfkd(s str) str` is Normalization Form KD: the same with compatibility decompositions (`ﬁ` to `fi`, `①` to `1`, `²` to `2`, fullwidth to plain).

#### More on std.unicode.3

`nfkc(s str) str` is Normalization Form KC: `nfkd(s)` followed by canonical composition. Two strings that are canonically equivalent have the same `nfc` and the same `nfd`; compare those, not the strings, when text comes from different sources.

#### More on std.unicode.5

The result is for comparing and keying text without case, not for display: use `s.to_lower()` to show text in lower case. Folding does not depend on language (no Turkish dotless `i` rules).

#### More on std.unicode.6

It ignores case and canonical equivalence, so `"STRASSE"` matches `"straße"` and `"Å"` matches `"a"` followed by U+030A. To key a map by caseless text, store `unicode.nfd(unicode.casefold(unicode.nfd(s)))`.

#### More on std.unicode.7

It removes accents that are marks (`é`, `ü`, `å`) and keeps letters whose shape has no decomposition (`ø`, `ł`, `đ`). It is not a transliteration: non-Latin scripts keep their letters and lose only their marks.

#### More on std.unicode.8

Joining the result gives `s` back; an empty `s` gives `[]`. `grapheme_count(s str) int` is `graphemes(s).len()` without building the pieces. Use these to count, cut or reverse what a reader sees as characters: `unicode.graphemes(s).take(10).join("")` keeps whole clusters.

#### More on std.unicode.10

A cluster takes the width of its widest character; two regional indicators (a flag) take 2; a character that has the Emoji property followed by U+FE0F (the emoji presentation selector) takes 2, as in `"❤️"`, where `"❤"` alone takes 1; an emoji `ZWJ` sequence takes 2; and an Indic conjunct (a consonant, a virama and a consonant) takes 1. Escape sequences are ordinary control characters here: `std.textwrap.width` skips them first. Terminals differ on sequences; this is the common behaviour of those that segment by grapheme cluster. `s.len()` counts characters, `grapheme_count` counts clusters, `width` counts columns.

#### More on std.unicode.11

Joining the result gives `s` back. A piece ends with the spaces that follow its text. A piece that ends with a newline character (`\n`, `\r\n`, a vertical tab or form feed, U+0085, U+2028, U+2029) ends a line (a mandatory break); after any other piece a line may break but need not. The text is not cut inside a word, after an opening bracket, before a closing one or before a no-break space; Chinese and Japanese text may break between most characters; `"fox-jumps"` may break after the hyphen. An empty `s` gives `[]`. To wrap, add pieces to a line while `width` of the line fits.

#### More on std.unicode.12

`"can't"`, `"3.14"`, `"foo_bar"` and a letter with its accents are one segment each; `"Hello, world"` gives `["Hello", ",", " ", "world"]`. The algorithm uses no dictionary, so text in a script written without spaces (Chinese, Japanese, Thai) is cut by character class only: Han characters one at a time, a run of Katakana or of Thai letters whole. `words(s str) List[str]` is the segments that hold a letter or a digit (an ALetter, Hebrew letter, numeric or Katakana character, or one for which `c.is_alpha()` holds), in order, so it drops spaces and punctuation. An empty `s` gives `[]` from both.

#### More on std.unicode.9

`east_asian_width(c char) str` is the width class itself: `"N"`, `"A"`, `"H"`, `"Na"`, `"W"` or `"F"`.

## Display width

**std.unicode.9** — `char_width(c char) int` is the terminal columns one
character takes: 0 for a control character (code under 32, or 127 to 159, a
tab included), a nonspacing or enclosing mark (general category Mn, Me), a
format character (Cf, such as the zero-width space and joiner), a line or
paragraph separator, and a Hangul medial vowel or final consonant (U+1160 to
U+11FF, U+D7B0 to U+D7FF), which draws inside the syllable before it; 2 for a
character whose East Asian Width ([UAX #11](https://www.unicode.org/reports/tr11/))
is W or F, which includes every emoji with an emoji presentation; 1 for the
rest, ambiguous (A) characters, the soft hyphen (U+00AD), which terminals
draw, and unassigned characters included, except that an unassigned code point
in the CJK ideograph blocks and in planes 2 and 3 is 2, as UAX #11 says. Details: [below](#more-on-stdunicode9). *(ADR 1296)*

```ail rules=std.unicode.9
fn main()
    print(unicode.char_width('a'))                  # 1
    print(unicode.char_width('日'))                 # 2
    print(unicode.char_width(char.from_code(0x301) else ' '))   # 0: a combining accent
    print(unicode.east_asian_width('日'))           # W
    print(unicode.east_asian_width('é'))            # A
```

**std.unicode.10** — `width(s str) int` is the columns `s` takes, counted by
extended grapheme cluster (`std.unicode.8`) so that what a terminal draws as
one cell group counts once. Details: [below](#more-on-stdunicode10). *(ADR 1296)*

```ail rules=std.unicode.10
fn main()
    print(unicode.width("hello"))                           # 5
    print(unicode.width("日本語"))                          # 6
    print(unicode.width("e\u{301}"))                        # 1
    print(unicode.width("\u{1F1EB}\u{1F1F7}"))              # 2: a flag
    print(unicode.width("\u{2764}\u{FE0F}"))                # 2
    print(unicode.width("\u{1F468}\u{200D}\u{1F469}"))     # 2
```

## Line breaking

**std.unicode.11** — `line_segments(s str) List[str]` cuts `s` into the
pieces after which a line may break, by the line breaking algorithm of
[UAX #14](https://www.unicode.org/reports/tr14/) (rules LB2 to LB31, the
default, untailored behaviour, with the classes AI, SG and XX read as AL, SA
as CM or AL by general category, and CJ as NS, as rule LB1 says). Details: [below](#more-on-stdunicode11). *(ADR 1296)*

```ail rules=std.unicode.11
fn main()
    print(unicode.line_segments("The quick fox-jumps").join("|"))   # The |quick |fox-|jumps
    print(unicode.line_segments("a\u{A0}b c").join("|"))            # a b |c  (no break at the no-break space)
    print(unicode.line_segments("\u{65E5}\u{672C}\u{8A9E}").len())   # 3
```

## Word segmentation

**std.unicode.19** — *(experimental)* `line_segments_web(s str) List[str]` is `line_segments` (`std.unicode.11`) with the tailoring that browsers
apply (ICU's default line break rules): no break after a solidus, or any other class SY character, when a letter or a
digit follows it (classes AL, HL and NU), so `and/or` and the path of a URL stay whole. Every other rule is as in
`std.unicode.11`; a space after the solidus still allows the break. The untailored `line_segments` is unchanged and stays
the one that follows UAX #14 exactly. Only this one tailoring is made; ICU's others (quotation marks, hyphen and
number-sign cases) are not. *(ADR 1387)*

```ail rules=std.unicode.19
fn main()
    print(unicode.line_segments("and/or").join("|"))           # and/|or
    print(unicode.line_segments_web("and/or").join("|"))       # and/or
    print(unicode.line_segments_web("a/ b").join("|"))         # a/ |b
```

**std.unicode.12** — `word_segments(s str) List[str]` cuts `s` at every word
boundary of [UAX #29](https://www.unicode.org/reports/tr29/) (rules WB3 to
WB999): each word, each run of spaces, each punctuation mark and each
ideograph is a segment, so joining the result gives `s` back. Details: [below](#more-on-stdunicode12). *(ADR 1296)*

```ail rules=std.unicode.12
fn main()
    print(unicode.word_segments("Hello, world!").join("|"))        # Hello|,| |world|!
    print(unicode.words("Hello, world! 3.14 can't").join("|"))     # Hello|world|3.14|can't
    print(unicode.words("... ---").len())                          # 0
```

#### More on std.unicode.15 to std.unicode.18

`tests/cases/std_unicode_bidi.ail` runs a sample of `BidiTest.txt` and `BidiCharacterTest.txt` (Unicode 16.0.0) through
these functions, and `tools/native/unicode-text/bidi_conformance.ail` runs both files whole: every level and every
visual order matches, including the examples with paired brackets. The tables (classes, paired brackets,
mirroring) are written by `tools/native/gen_unicode_text.py`. The rules L3 (combining marks after their base) and L4 are
not applied to a string: `bidi_mirror` gives the mirrored character for a caller that draws, and `bidi_order` leaves
a combining mark where it is. `bidi_levels` and `bidi_order` treat `s` as one line; to lay text out in several lines,
break it first (`line_segments`) and run the functions on each line, which gives each line the levels the
paragraph would give its characters only when the line starts a paragraph. For a mix of left-to-right and right-to-left text in a
paragraph, `dir` is usually `Auto`.
