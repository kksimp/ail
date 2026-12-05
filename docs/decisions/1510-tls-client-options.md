# 1510. TLS client options: roots, verification, server name, client certificate, ALPN

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2274; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.112, std.net.113](../spec/17-std.md)

## Context

`connect_tls` always trusted the system roots, sent the dialled host as SNI and checked it, presented no
certificate, and offered no ALPN. A reverse proxy needs each of these for its backends: a private CA, an opt-out
for test backends, a name other than the address dialled, mutual TLS, and `h2` for gRPC backends. nginx, Caddy and
Traefik all expose them, and Allium's configuration has them.

## Decision

- One value, `net.TlsOptions { roots, verify, server_name, client, alpn }`, from `net.tls_options()`, and one call
  `net.connect_tls_with(host, port, ms, opts)`. The plain calls keep their behaviour.
- `roots` is PEM text, parsed once per call; `""` keeps the system roots (and `SSL_CERT_FILE`).
- `verify = false` skips the chain and name check only; the server's CertificateVerify is still checked against its
  leaf, so a connection still proves key possession.
- `server_name` replaces the dialled host for SNI, the name check and the session cache key.
- `client` reuses the server's certificate loader (`tk_from_pem`, ECDSA P-256 or RSA) and signer; the scheme comes from
  the CertificateRequest's `signature_algorithms`. No match, or no `client`, answers with an empty Certificate as
  before, which a server that requires one refuses.
- `alpn` is any list of names, at most 200 bytes in all so the ClientHello keeps its fixed buffer.
- The session ticket cache key includes `verify`, a hash of `roots` and of the client certificate, and the ALPN list,
  so a ticket made under one set of checks is never used under another.
- Runtime: `compiler/rt/native/tls_copts.ail`; `tls_client.ail` gains `tc_connect_full` and four one-line hooks
  (ALPN offer and answer, roots and verdict, the client's certificate). The client keeps its options at state words
  408 to 424, which only server connections used.
- Tests: `tests/native/run/net_tls_options.ail` (defaults, refusals) and `tools/native-tls/client-options-check.sh`
  against `openssl s_server` (custom roots, system roots refusing a private CA, verify off, server name, the name check
  on an IP, ALPN, ECDSA and RSA client certificates against `-Verify 1`, none against it).

## Rejected alternatives

- **Keyword arguments on `connect_tls`.** AIL has none; separate calls per setting multiply (`connect_tls_roots`,
  `connect_tls_client`, ...).
- **Fields on `net.Options`.** Those configure HTTP requests; most fields mean nothing to a raw connection.
- **`verify = false` skipping CertificateVerify too.** It costs nothing to keep and stops a passive certificate copy.
- **A file path for `roots`.** The program can read the file; text also serves roots built in memory.
