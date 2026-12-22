# 1672. `crypto.aead_key` prepares an AES key once

- **Status:** Accepted
- **Date:** 2026-12-21
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2643; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.crypto.15](../spec/17-std.md)
- **Extends:** [ADR 1504](1504-quic-crypto.md)

## Context

`crypto.aead_seal`, `aead_open` and `hp_mask` expanded the AES key on every call: 1,248 bytes allocated, the key
schedule, and one block for the GHASH key. QUIC makes two such calls per packet under keys that last the connection.
In Allium's HTTP/3 row that was 8% of the server's CPU in `aes_setup`, and about a tenth with its allocations (#2643).

## Decision

- `crypto.aead_key(suite, key) bytes` returns the prepared key. The three functions take it where they take a key; the
  suite, nonce and the rest of the call stay as they are. A program changes the line that derives the key and nothing
  else.
- The value holds the schedule and the suite's number. Its length (1,256) tells it from a plain key of 16 or 32 bytes.
- A program can build any `bytes`, so each call checks what the cipher trusts: the suite, the round count, and, for
  a schedule made for the AES instructions, that this CPU has them. A bad one traps; it can't read out of bounds or
  run a missing instruction. Other bytes of a forged value only give a wrong ciphertext.
- For ChaCha20-Poly1305, which has no key schedule, the prepared key is the key.
- The prepared key is an ordinary collected value, not wiped when it dies, as the key it came from.

## Rejected alternatives

- **A distinct type `crypto.AeadKey` with `seal`, `open` and `mask` methods.** The checker would refuse a key of the
  wrong kind, but the module would have two spellings of the same three operations, and every program that wants the
  speed would rewrite its calls. The suite check catches the mix-up at the first call.
- **A cache of the last expanded keys in the runtime.** No API change, but hidden state per thread, a comparison of the
  key on every call, and misses once a worker serves more connections than the cache holds, which is Allium's case.
- **Preparing keys in Allium.** The schedule is the runtime's, and it depends on the CPU.
