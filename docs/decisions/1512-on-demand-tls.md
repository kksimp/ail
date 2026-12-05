# 1512. On-demand TLS certificates: a handshake waits for a pair the program adds

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2277; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.115, std.net.116](../spec/17-std.md)

## Context

A server with on-demand TLS (Caddy's feature, Allium's `on_demand`) gets certificates for names not known in
advance, at the first handshake for each name, after asking whether the name is allowed. `set_certs` serves every
later handshake, but the first one had no hook: the runtime picked a pair inside the handshake (`ts_pick`) and the
program never saw the name.

## Decision

- `l.on_demand(wait_ms)` turns it on. In `ts_pick`, before a pair is chosen, a handshake whose SNI no pair covers
  (exact or wildcard, challenge pairs aside) queues the name and polls the listener's certificate set every 10 ms for
  up to `wait_ms`. When a set appears that covers the name, the handshake switches to it and picks from it;
  otherwise it goes on as before (the first pair).
- `l.unknown_name(ms) str?` hands the program the queued names in order. The program checks the name (an `ask`
  endpoint, a list), gets the certificate (ACME, a store) and calls `set_certs` with the larger list. The name is
  queued once while it waits; a later handshake can queue it again after it is taken.
- The block (wait, queue, lock) hangs off the certificate set (`TKS_OD`) and is carried by `set_certs`, OCSP updates
  and every other set copy, so the setting survives renewals.
- The wait happens inside the `accept` running the handshake; servers using it accept from several tasks, which
  Allium already does.
- Runtime: `compiler/rt/native/tls_on_demand.ail`; one call in `ts_pick`. Tests: `tests/native/run/net_on_demand.ail`
  (refusals, the empty queue, after `set_certs`, after `close`) and `tools/native-tls/on-demand-check.sh` against
  `openssl s_client` (a known name, a name the program answers and the client verifies, a name it never answers).

## Rejected alternatives

- **A callback, `l.on_unknown_name(|name| ...)`.** Runtime code calling back into a closure from inside a handshake
  has no precedent in the native runtime, and the callback would run on whatever task is accepting; a queue keeps the
  program's own task in charge.
- **A two-step accept (`accept_hello`, then `finish(cert)`).** Changes every TLS server's accept loop for one feature.
- **Waking the handshake through a channel instead of polling.** 10 ms polling only runs during a first handshake for
  an unknown name, which waits for an ACME order anyway.
