# 1367. Static files decode `%XX`; host names without case; TLS `close_notify`

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [http.serve.2, http.file.1](../spec/std-net-http.md), [std.net.2, std.net.13](../spec/17-std.md)
- **Amends:** [ADR 0755](0755-http-serve-dir.md) (its rejected alternative "Decoding `%XX`")

## Context

A third survey put the HTTP server in front of curl and raw sockets (55 requests), the TLS client in front of
`openssl s_server` (30 cases of certificate, cipher suite and group) and the TLS server in front of curl and
`openssl s_client` (22 cases). Request parsing, framing, keep-alive, ranges, conditional answers, every certificate
check (name, dates, issuer, key usage, chain, signature) and every refusal were right. Three things were not what the
other side expects:

1. `http.serve_dir` and `Router.static` used the path as sent (ADR 0755), so `GET /my%20file.txt` looked for a file
   named `my%20file.txt`. A browser always escapes a space and every non-ASCII letter: a file with either in its name
   could not be fetched at all.
2. `net.get("http://LOCALHOST:8080/")` failed with `not_found`: `localhost` and the names of the hosts file were
   compared with the case of their letters.
3. A TLS connection was closed without the `close_notify` alert, by the client and by the server.
   `openssl s_client` reported `unexpected eof while reading` after every `Connection: close` answer, and Python's
   `ssl` raises on it unless told to ignore a ragged end.

## Decision

1. **A path segment is percent-decoded once before it names a file**, and the refusals are judged on the decoded
   name: `..`, or any `/`, backslash, colon or NUL in it, is `403`. A segment that does not decode (a `%` without two
   hexadecimal digits, bytes that are not UTF-8) is `404`. A `+` stays a `+`: it is a space only in a query. The path
   is split at `/` before decoding, so an escaped `/` can never add a segment.
2. **A host name is lowered before it is looked up** (`net_resolve`), as RFC 4343 has names compare.
3. **Closing a TLS connection sends `close_notify` first** (RFC 8446, 6.1), under the current write keys, with one
   send and no waiting: a peer that is not reading, or has gone, is closed on as before. Nothing is sent before the
   keys are on.

## Consequences

- `tests/cases/std_http_files_decoded.ail` asks for 26 paths that try to leave the root or do not decode
  (`%2e%2e/`, `%2E%2E%2F`, `..%2f`, `%5c`, `%3a`, `%00`, `%252e%252e`, an escaped `/` inside a segment, overlong
  UTF-8) and gets `403` or `404` for each, never the file placed beside the root; it also fetches a name with a
  space and a non-ASCII name, directly and over loopback with the host in capitals.
- A file whose name holds a literal `%` is now asked for as `%25`, as on every other server. A site that relied on
  `%XX` staying as written (a file really named `a%20b.txt` fetched as `/a%20b.txt`) must ask for `/a%2520b.txt`.
- `tools/native-tls/server-check.sh` fails when OpenSSL reports a cut stream after an answer.
- The three changes are in `std/net/fileserve.ail` and the native runtime (`net.ail`, `net_serve.ail`,
  `tls_client.ail`), the same code on the three systems; they have run on Linux only before the gate.

## Rejected alternatives

- **Keep the path as sent** (ADR 0755): the second check for `..` that it wanted to avoid is five comparisons on
  the decoded segment, and without decoding the server cannot serve an ordinary file name.
- **Decode the whole path, then split it:** `a%2fb` would become two segments and `..%2f` a parent step; splitting
  first keeps one sent segment one name.
- **Decode until nothing changes:** double decoding is how `%252e%252e` becomes `..` in servers that do it.
- **`404` for the refused segments too:** `403` is what the plain forms already answer (`http.file.1`), and the two
  should not differ by spelling.
- **Wait for the peer's `close_notify` before closing:** not required by TLS 1.3, and a peer that never answers
  would hold the close.
- **Pipelined requests:** a second request sent before the first answer is not served; the first answer says
  `Connection: close` (`std.net.22`), which a client must be ready for. Left as it is.
- **An Ed25519 or P-384 server key, P-256-only key exchange on the server:** outside `std.net.47`; unchanged.
