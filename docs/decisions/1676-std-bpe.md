# 1676. `std.bpe`: byte-level byte-pair encoding

- **Status:** Accepted
- **Date:** 2026-12-19 (landed; recorded after the fact on 2026-12-22)
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 — Standard library
- **Spec rules:** std.bpe.1 to std.bpe.6 ([std-bpe.md](../spec/std-bpe.md))
- **Landed in:** #2811 (chain175, #2828)

## Context

GPT-2, Qwen2 and Qwen3, Llama 3 and the text encoders of many music and image models share one kind of tokenizer:
text is split by a pattern, each piece's UTF-8 bytes are written as printable characters, and neighbours are merged by
rank. Ail-LLM's music front end had its own copy. The designer's standing rule is that general pieces built in other
projects come to AIL as std modules.

## Decision

1. `bpe.new(tokens, merges, split)` takes plain lists, and `with_special`, `encode`, `decode`, `size` and `id` work on the
   value. `byte_chars` and `pre_tokenize` are public, since a caller that builds or checks a vocabulary needs them.
2. `Split` names three patterns, `Gpt2`, `Qwen2` and `Llama3`. They are matched by hand over `std.unicode`'s classes, in one
   pass.
3. Unicode normalization is the caller's (`unicode.nfc` where a tokenizer asks for it), so the module does one job.
4. An id or a character that is not in the vocabulary is skipped rather than an error.

## Measured

From the pull request (cloud x86-64): `pre_tokenize` equals Python `regex` on 312 texts for each pattern; `encode` with
Qwen3's vocabulary (151,643 tokens) gives the ids of the Hugging Face `tokenizers` library on the same texts;
6,162 tokens take 9 ms and building the tokenizer 79 ms.

## Rejected alternatives

- **The patterns through `std.regex`:** they need `\p{L}`, `\p{N}` and a lookahead; by hand they are one pass with no
  backtracking.
- **A heap of pairs for merging:** pieces are words, rarely over 20 bytes, so rescanning a piece after each merge is cheap.
- **Reading `tokenizer.json` or GGUF here:** callers have their own readers, and the module then depends on neither.

The reason for point 4 is not recorded in the pull request.
