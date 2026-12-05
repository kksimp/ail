# 1511. `Listener.start_tls`: TLS on a listener the program already has

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2278; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.114](../spec/17-std.md)

## Context

`listen_with` (std.net.103) gives a plain listener a shared port, a backlog, or an inherited descriptor, which binary
upgrades with no dropped connections need. Every TLS listener came from `listen_tls_certs`, which opens its own
socket from an address, so an HTTPS port could not be adopted, shared or given a backlog. The issue asked for
`listen_tls_with(addr, opts, certs, protocols)`.

## Decision

- `l.start_tls(certs, protocols) ! NetError` turns any plain listener into a TLS listener with the same certificate
  set `listen_tls_certs` builds (pairs, ALPN list, a new session ticket key). Accepts from then on run the
  handshake; the set is stored atomically, so an `accept` already waiting picks it up for its next connection.
- It fails without changing the listener when the listener already speaks TLS, the certificate list is empty or a
  pair does not load, or the listener is closed.
- Runtime: `compiler/rt/native/tls_listen_adopt.ail`, reusing `tks_protocols`, `tks_load` and `tks_new`.
- Test: `tests/native/run/net_listener_start_tls.ail` (refusals, then a TLS echo to `connect_tls` trusting the test
  CA).

## Rejected alternatives

- **`listen_tls_with(addr, opts, certs, protocols)`**, the issue's shape. It repeats every `listen_with` option in a
  second call and needs a third for the next way of making a listener (Unix sockets, std.net.110); a method composes
  with all of them. It also could not be built until `listen_with` lands, while the method does not depend on it.
- **A `tls` field on `ListenOptions`.** Certificates are not a socket option, and `set_certs` already treats the set
  as the listener's state.
