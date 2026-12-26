# 1504. QUIC packet protection in `std.crypto`

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2291; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.crypto.12, std.crypto.13, std.crypto.14](../spec/17-std.md)
- **Extends:** [ADR 1238](1238-std-crypto-seal-open.md)

## Context

HTTP/3 runs on QUIC (RFC 9000), whose packets are protected with the TLS 1.3 AEADs under a nonce built from the
packet number, with a header protection mask, and with keys from HKDF-Expand-Label (RFC 9001 section 5). Allium
builds QUIC transport, QPACK and HTTP/3 in AIL on `net.udp`. `crypto.seal` (std.crypto.9) chooses a random nonce,
adds it to its output and takes only 32-byte keys, and `hkdf_sha256` has no TLS label or SHA-384, so the
cryptography could not be written on `std.crypto`. The TLS runtime already had every primitive.

## Decision

- `crypto.aead_seal(suite, key, nonce, plaintext, aad)` and `aead_open(...) bytes?`: the caller's 12-byte nonce,
  ciphertext and tag only. `crypto.hp_mask(suite, hp_key, sample)`: the five-byte mask. `crypto.hkdf_extract(hash,
  salt, ikm)` and `crypto.hkdf_expand_label(hash, secret, label, context, length)`.
- A suite is named as TLS 1.3 names it (`TLS_AES_128_GCM_SHA256`, `TLS_AES_256_GCM_SHA384`,
  `TLS_CHACHA20_POLY1305_SHA256`), the name a handshake reports, so the program passes it on without a mapping. A
  hash is `"sha256"` or `"sha384"`. A wrong name or length traps: it is the program's mistake, as in std.crypto.9.
- The runtime (`compiler/rt/native/crypto_quic.ail`) calls the TLS client's AES (bit-sliced, or the AES and
  carry-less multiply instructions), ChaCha20-Poly1305 and HKDF; nothing new is written below them. The internal
  `crypto_aead_seal`/`crypto_aead_open` helpers of std.crypto.9-10 became `_alg` so the runtime's names stay one
  namespace.
- Checked against every value of RFC 9001 appendix A: the initial secrets and keys, both Initial packets protected
  byte for byte (AES-128-GCM), and the ChaCha20-Poly1305 short header packet; AES-256-GCM and SHA-384 against
  Python `cryptography` (OpenSSL) on the same inputs (`tests/native/run/crypto_quic.ail`).
- The QUIC TLS handshake (CRYPTO frames without records, `std.net.quic_tls`) is a separate step on the TLS server.

## Rejected alternatives

- **A `quic` module that protects whole packets.** Packet layout, packet number encoding and key update are
  transport logic that Allium owns and changes; the primitives are what only the runtime can give.
- **Algorithm names (`"aes-128-gcm"`) instead of suite names.** The handshake hands the program a suite; a second
  vocabulary adds a mapping to get wrong. The hash for HKDF is named on its own because the Initial keys use
  SHA-256 whatever the suite.
- **Failing with an error value on a bad length.** Lengths come from the suite the program already chose; a
  mismatch is a bug, which std.crypto traps elsewhere.

## Amendment 2026-12-26: `crypto.quic_seal` seals a packet in one value

**Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); not syntax

A sender put a packet together with `aead_seal` and `hp_mask` in three copies of its payload: the frames joined into
the plaintext, the sealed text, and the header in front of it, since a `bytes` value cannot be changed or grown in
place. `crypto.quic_seal(suite, key, hp_key, nonce, head, pn_len, parts)` copies the parts once into the packet,
encrypts them there and masks the header there (std.crypto.13).

The packet's layout stays the program's, as decided above: it writes the header and the packet number, chooses the
nonce and the keys, and splits its frames as it likes. The function only does the two steps that need the packet to
be mutable.

Rejected:

- **`aead_seal` with a list of parts and a prefix.** The mask still needs a copy of the packet, for five bytes.
- **Sealing onto a `List[u8]`.** The program could mask it in place, but a socket sends `bytes`, one more copy.
- **`quic_open` as its mirror.** The first byte and packet number must be read before the nonce is known, so the
  steps cannot be one call without the layout, and an opened packet is already copied once only.
