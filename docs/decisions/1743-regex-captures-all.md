# 1743. `Regex.captures_all`, and a search that starts from a character every match holds

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library, speed
- **Spec rules:** std.regex.31

## Context

A program that wants the groups of every match had two ways: `find_all`, then `captures` on each match's text
(every match is read twice, a new matcher is set up per match, and the positions of the groups are lost), or a
loop over `captures_at`. The benchmark `regex_capture` (four groups, 760,000 matches in 50 MB) took 0.66 s
against 0.19 s for PCRE2 with its JIT and 0.21 s for the Rust `regex` crate, and `regex_alt`
(`apple|banana|cherry`) 0.134 s against 0.090 s and 0.048 s.

Three costs stood out (callgrind, cloud Xeon):

- the second pass per match: `new_vm` and `captures_of` were 36% of `regex_capture`;
- the forward DFA steps every byte of the text when a match may start with a common character (`[a-z]`), at
  about 12 instructions and one dependent load a byte;
- for an alternation of words the two-set filter (first character in a set, next character in a set) passes
  the first character of one word before the second of another, and every such place costs a call.

## Decision

- **`re.captures_all(text) List[Captures]`** (std.regex.31, experimental), also `regex.captures_all(re, text)`:
  one search over the text with every group, then one `Captures` per match. Same matches as `find_all`.
- **A required character.** When one consuming instruction of the program is on every path from the start to
  `Match`, its set has no lower-case letter, digit or space, and no instruction that can run before it takes a
  character of that set, the forward search jumps to the next character of the set and walks back over the
  characters that may precede it. No match that holds that character can start earlier, and none can lie
  wholly before it, so the DFA starts there. Used only when a match can start with a lower-case letter or a
  space (else the existing start search is at least as good) and no instruction takes a character outside
  ASCII. `[a-z]+[0-9]+@...` searches for `@`.
- **Exact pairs.** When a match starts with one of at most three ASCII characters and each is followed by a
  character of one range, the start search tests the pairs themselves, eight places at a time
  (`a` then `p`, `b` then `a`, `c` then `h` for the three words above).
- The start search is skipped when the byte at hand leaves the start state, and reads its second-set constants
  only at a candidate.

Matches, groups, limits and traps are unchanged: the DFAs, the one-pass group table and the Pike VM run as
before from a later starting place. Texts with characters outside ASCII take the same paths as before.

## Measured (cloud Xeon 2.1 GHz, one thread, least of 7, 50 MB of text)

| program | before | after | PCRE2 JIT | Rust `regex` |
|---|---:|---:|---:|---:|
| regex_capture (now with `captures_all`) | 0.665 s | 0.464 s | 0.19 s | 0.21 s |
| regex_alt | 0.134 s | 0.092 s | 0.090 s | 0.048 s |
| regex_class | 0.166 s | 0.152 s | 0.066 s | 0.18 s |

Instructions: regex_capture 571 M to 362 M (at 5 MB), regex_class 148 M to 142 M, regex_scan 180.8 M to
181.8 M (+0.6%: it uses none of the new searches and pays their tests). regex_alt executes 8% more
instructions and is 31% faster: the exact test has no mispredicted branch per candidate.

450,000 random patterns with random texts (alternations of words, classes, repeats, groups, a required
punctuation character, characters outside ASCII) give the same matches and groups as the engine before the
change.

## Rejected alternatives

- **A lazy iterator over matches**: the language has no user-defined iterators for `for`; a list is what
  `find_all` returns.
- **A required set with digits** (`[a-z]+[0-9]{2,4}` searching for a digit): text is full of digits; regex_scan
  ran 6% more instructions.
- **Removing the per-step bounds check of the DFA table**: needs an unchecked load in library code.
- **A vector search for the required character**: there is no byte-set search primitive for library code; the
  word-at-a-time search is one instruction a byte already.

## What is left

`regex_capture` is still 2.3 times PCRE2: about 4,700 instructions a match, of which 1,200 make the five group
strings (about 160 instructions for a short `slice`), 700 are the one-pass group run and 600 the walk back to
the start. Short string slices are the next thing to make cheaper, for every program.
