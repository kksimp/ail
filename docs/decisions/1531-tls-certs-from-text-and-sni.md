# 1531. TLS certificates from text, and one listener for many names (SNI)

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.97](../spec/17-std.md), amends [std.net.47](../spec/17-std.md)

## Context

The TLS server of [ADR 1237](1237-tls-server.md) holds one certificate, read from two PEM files when the
listener opens. A web server in front of many sites (the Allium server's v1 spec, sections 3.4 and 5.4) needs:

1. one port answering for many host names, each with its own certificate, chosen by the name the client sends in
   the `server_name` extension (SNI, RFC 6066), with an ECDSA and an RSA certificate side by side for the same names;
2. certificates it holds as text: fetched by ACME, read from a secret store, or generated, without writing key files;
3. renewal without closing the listener, since closing drops every waiting client and opens a window where the port
   refuses connections.

## Decision

1. **`struct TlsCert { cert str, key str }`**: a chain and its key as PEM text. A plain data struct, so a program
   builds, logs (minus the key) and compares them like any other value. The same key kinds as `std.net.46`.
2. **`net.listen_tls_certs(addr, certs List[TlsCert], protocols List[str]) Listener ! NetError`**: `listen_tls_alpn`
   with a list of pairs. An empty `protocols` agrees on none, as before.
3. **The pick, per handshake**: exact DNS name, then wildcard, then the first pair; at each level a pair whose key
   signs with a scheme the client offered comes first. Names are compared in lower case without a final dot. Only
   DNS subject alternative names count, as clients check (RFC 6125 retired the common name).
4. **`l.set_certs(certs) ! NetError`** loads every pair, then swaps the listener's set with one atomic store.
   A handshake keeps the set it started with, so nothing in flight changes under it. A failed load swaps nothing.
5. **`c.server_name() str`**: the name the client asked for, for routing by host before any HTTP is read (TCP
   proxying with TLS termination, logs).
6. **The runtime**: the listener's `NET_TLS_CFG` word now holds a set (`TKS_*` in `tls_server.ail`: the pairs, the
   ALPN list, the longest Certificate message). Each pair keeps its DNS names, parsed once at load. The single-pair
   functions build a set of one, so their behaviour is unchanged.

## Rejected alternatives

- **A `TlsConfig` handle with `add`, `remove` and builder methods**: more surface, mutable shared state between
  tasks, and a reload is then many calls with a window where the set is half built. A list swapped whole is atomic
  by construction.
- **Paths in `TlsCert`**: ties the certificates to files and adds `fs` to the effects; `fs.read_text` is one call.
- **A callback that picks the pair** (Go's `GetCertificate`): runs program code inside the handshake, on the accept
  path, where a slow or trapping callback stalls every client. The fixed rule covers what nginx, Caddy and HAProxy do
  by default. On-demand certificates (ACME at the first handshake) can use `set_certs` from another task.
- **Matching the common name** when there are no SANs: browsers and the TLS client of `std.net.5` ignore it.
- **Refusing a client whose name matches nothing** (the `unrecognized_name` alert): most servers answer with a
  default certificate, and the client's own check then fails with a clear message. Allium can refuse by name
  itself after `server_name()`.

## Consequences

- A certificate renewal is one `set_certs` call; existing connections are untouched.
- The listener's set is immutable once built, so the handshake reads it with no lock.
- The per-handshake cost of the pick is a walk over the pairs' names: linear in the number of certificates. Sites
  with thousands of names may want a map later; measured when Allium's benchmarks need it.
