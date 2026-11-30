# 1372. Std gaps reported from the field: ticket cache, read buffer, connect timeouts, zstd

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.26, std.net.77-79](../spec/17-std.md), std.tls.5
- **Issues:** #1739, #1740, #1747, #1760, #1758, #1743

## Context

A browser written in AIL filed its std gaps as issues. Four of them are decided here; the rest of the batch gets its own
section as it lands.

1. **#1739.** Six tasks fetching from one host with session tickets on failed with `bad_record_mac` in 24 of 60
   requests. The ticket taken from the cache was copied into a `bytes` block, which the collector does not scan, so the
   ticket and the pre-shared key it points to could be freed between the ClientHello and the key schedule whenever
   another task's allocation started a collection. One task rarely collects in 60 short requests.
2. **#1740.** A response head that arrives in tiny TLS records (an intercepting proxy does this) doubled the read buffer
   on every read until the allocation limit trapped. `net_room` grew the buffer whenever the read position was 0, not
   when the buffer was full.
3. **#1747.** `net.connect`, `net.connect_tls` and `websocket.connect` always ran the connect under the 30 s default.
4. **#1760.** The HTTP client did not offer or decode `zstd`, although `compress.unzstd` exists.

5. **#1758.** A program could not learn how its requests were carried; only the `AIL_NET_DEBUG` text said.
6. **#1743.** Every full handshake checked every certificate signature of the chain again.

## Decision

1. The cache entry the client takes a ticket into is a scanned object (kind 4). Single use stays as `std.tls.5` has it.
2. A read grows the buffer only when it is full.
3. `net.connect_within(host, port, ms)`, `net.connect_tls_within(host, port, ms)` and
   `websocket.connect_within(url, ms)` (`std.net.77`) take a connect timeout in milliseconds. The existing calls are
   these with 30000.
4. The default `Accept-Encoding` is `gzip, deflate, br, zstd` on HTTP/1.1 and HTTP/2, and a `zstd` body is decoded
   like the others (`std.net.26`), up to 256 MiB.

5. `net.stats() Map[str, int]` (`std.net.78`) returns eight process-wide counters (connections opened and reused,
   full and resumed TLS handshakes, HTTP/1.1 requests, HTTP/2 streams, bytes in and out). A map, not a struct, so
   the set can grow without a new type. It is held in runtime global slot 74.
6. A signature that verified is remembered as the pair of SHA-256 digests of the two certificates (`std.net.79`,
   slot 73). The answer depends on those two certificates alone, so the cache can neither accept a chain that
   should fail on dates, names, usage, constraints or trust (all still checked) nor skip the server's
   CertificateVerify. Fixed-limb P-256 and P-384 arithmetic, the other half of #1743, is not done here.

## Consequences

- `tools/native-tls/resume-check.sh` runs six tasks against `openssl s_server` with tickets on and fails on any error
  (before: 24 of 60; after: 0, 54 resumed).
- `tests/cases/std_net_tiny_segments.ail` sends a head one byte at a time and used to trap out of memory.
- `tests/cases/std_net_gzip.ail` decodes a frame made by libzstd (`ZSTD_compress`, level 3).
- `tests/cases/std_net_stats.ail` checks the counters over loopback; `resume-check.sh` checks that `net.stats()` agrees
  with the handshakes `AIL_NET_DEBUG` names.
- The signature cache is correct but its speed-up is **not shown**: against a local P-256 or P-384 chain the
  handshake took about 50 ms of waiting for `openssl s_server` and 7 ms of CPU with or without a hit, so the
  120-360 M instructions of the issue need a real certificate chain to see. The runtime global count is now 75.
- The connect timeout itself could not be tested against a host that drops SYNs in the cloud; the tests cover the
  accepted connection and the refused one.

## Rejected alternatives

- **A `ConnectOptions` record for `connect`:** the calls take plain arguments elsewhere and the language has no named
  arguments; one more function per call is the smaller change and keeps the old calls as they are.
- **A process-wide connect timeout setting:** hidden state a library cannot see.
- **Locking around the whole handshake per host:** it fixed the symptom by serialising every first connection.
- **Counters as a `NetStats` struct:** a new type in the checker and the runtime for eight numbers; a map keeps
  the surface small and lets keys be added.
- **Cache the verdict for a whole chain and host:** it would have to remember dates and names too, or ignore them.
- **Decode `zstd` only when the program asks for it:** a program that sets `Accept-Encoding` still gets the body as
  sent, as for the other encodings (`std.net.26`).
