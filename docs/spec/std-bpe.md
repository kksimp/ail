# Standard library: `std.bpe`

Chapter key: `std`

> **Status:** Drafted. Written in AIL (`std/bpe/bpe.ail`), ADR pending (number from the integrator).

Byte-level byte-pair encoding: the tokenizer of GPT-2 and of most later
language models (Qwen2 and Qwen3, Llama 3, and the text encoders of music and
image models). The vocabulary and the merges come from the model, for example a
GGUF file's `tokenizer.ggml.tokens` and `tokenizer.ggml.merges` or a
`tokenizer.json`. Every function is pure (`eff.infer.1`). The module is in
scope without `use` (`std.use.4`). Unicode normalization is the caller's: a
tokenizer whose `tokenizer.json` names an NFC normalizer is given
`unicode.nfc(text)`.

**std.bpe.1** — `byte_chars() List[str]` is GPT-2's map of each byte to one
printable character: the bytes 33 to 126, 161 to 172 and 174 to 255 are the
characters with those codes, and the other 68 bytes, in increasing order, are
U+0100, U+0101, and so on. A token's text in the vocabulary is its UTF-8 bytes
written with this map (a space is `Ġ`, U+0120). *(ADR pending)*

**std.bpe.2** — `pre_tokenize(text str, split Split) List[str]` splits `text`
by the pattern `split` names, matched left to right as a regular expression
with Unicode classes (`\p{L}` letters, `\p{N}` numbers, `\s` White_Space); the
pieces joined are `text`. `Split` is an enum:

| `Split` | pattern |
|---|---|
| `Gpt2` | `'s\|'t\|'re\|'ve\|'m\|'ll\|'d\| ?\p{L}+\| ?\p{N}+\| ?[^\s\p{L}\p{N}]+\|\s+(?!\S)\|\s+` |
| `Qwen2` | `(?i:'s\|'t\|'re\|'ve\|'m\|'ll\|'d)\|[^\r\n\p{L}\p{N}]?\p{L}+\|\p{N}\| ?[^\s\p{L}\p{N}]+[\r\n]*\|\s*[\r\n]+\|\s+(?!\S)\|\s+` |
| `Llama3` | `Qwen2` with `\p{N}{1,3}` for `\p{N}` |

*(ADR pending)*

```ail rules=std.bpe.1,std.bpe.2
fn main()
    print(bpe.pre_tokenize("I'm  don't 2024x", Gpt2))
    # ["I", "'m", " ", " don", "'t", " 2024", "x"]
    print(bpe.pre_tokenize("I'm  don't 2024x", Llama3))
    # ["I", "'m", " ", " don", "'t", " ", "202", "4", "x"]
```

**std.bpe.3** — `new(tokens List[str], merges List[str], split Split) Bpe` is
a tokenizer: a token's id is its index in `tokens`, and a merge is two token
texts joined by one space (`"Ġ t"`) whose rank is its index in `merges`.
*(ADR pending)*

**std.bpe.4** — `t.with_special(text str, id int) Bpe` is `t` where `text` in
the input is the token `id`, never split or merged; `id` need not be in
`tokens`. `t.encode(text str) List[int]` finds the special tokens first (the
earliest; at the same place, the longest), and splits the text between them
with `pre_tokenize`. Each piece's UTF-8 bytes become `byte_chars` characters,
and while two neighbours form a merge, the pair with the lowest rank (the
leftmost at a tie) is joined. The joined pieces' ids follow in order; a piece
that is not in the vocabulary gives the ids of its characters, and a character
not in it gives none. *(ADR pending)*

```ail rules=std.bpe.3,std.bpe.4
fn main()
    sp := bpe.byte_chars()[32]
    tokens := ["a", "b", "c", sp, "ab", "abc", "{sp}a"]
    t := bpe.new(tokens, ["a b", "ab c", "{sp} a"], Qwen2).with_special("<|end|>", 9)
    print(t.encode("abc ab<|end|>"))     # [5, 3, 4, 9]
```

**std.bpe.5** — `t.decode(ids List[int]) str` is the text of `ids`: a special
token is its text, any other token's characters are mapped back to bytes by
`byte_chars` (a character outside the map is its own UTF-8), and the bytes are
read as UTF-8 with U+FFFD for what is not. An id that is neither special nor
in `tokens` is skipped. `t.decode(t.encode(s)) == s` when every byte of `s`
has a token. *(ADR pending)*

**std.bpe.6** — `t.size() int` is the number of tokens, and `t.id(token str)
int?` the id of a token's text (its `byte_chars` form), or `none`.
*(ADR pending)*

```ail rules=std.bpe.5,std.bpe.6
fn main()
    sp := bpe.byte_chars()[32]
    t := bpe.new(["a", "b", sp, "ab"], ["a b"], Gpt2)
    print(t.decode(t.encode("ab ba")))  # ab ba
    print(t.size())                     # 4
    print(t.id("ab"))                   # 3
```

## Rejected alternatives

- **`std.regex` patterns.** The patterns need `\p{L}`, `\p{N}` and a lookahead
  (`(?!\S)`); written by hand over `std.unicode`'s classes they are one pass
  with no backtracking, and the pre-tokenizer of a 2,000-character lyric runs in
  well under a millisecond.
- **A heap of pairs for merging.** The merge loop rescans the piece after each
  merge (quadratic in a piece's length), as the reference tokenizers do;
  pieces are words, rarely over 20 bytes.
- **Reading `tokenizer.json` or GGUF here.** The callers already have their
  own readers; the module takes plain lists so it does not depend on either.
