# 1441. Faster first requests: `TCP_NODELAY`, one write for the HTTP/2 preface, side-by-side HTTP/1.1 dials, `net.preconnect`, a set-based `psl`

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.95](../spec/17-std.md), amends [std.net.94](../spec/17-std.md) (speed only)

## Context

Issues #1971, #1973, #1991 and #1998, found by the Garlic browser against Chromium:

1. **#1971.** No socket had `TCP_NODELAY`, and a new HTTPS connection sent six small writes after the handshake. Nagle's
   algorithm held all but the first until the peer's delayed ACK: the first request of a connection answered about 55 ms
   late.
2. **#1973.** The dial gate (tasks that start together share one HTTP/2 connection) held every later task until the first
   task's handshake ended. On an HTTP/1.1 origin those tasks then dialled one handshake later than they needed to.
3. **#1998.** There was no way to open a pooled connection without a request.
4. **#1991.** `psl.public_suffix` searched three large strings for `"|{rest}|"`: about 2 M instructions a call.

## Decision

1. **Every TCP socket gets `TCP_NODELAY`** (the sockets `net_sys_socket` makes and those `accept` returns; Linux, macOS,
   Windows). The HTTP/2 preface, SETTINGS and the connection WINDOW_UPDATE are written as one TLS record (64 bytes).
2. **An origin that answered ALPN with `http/1.1` is remembered for ten minutes** (sixteen origins, a hash each, in the
   pool object). Requests to it skip the dial gate and dial side by side. After waiting for a gate, a task looks for an
   idle HTTP/1.1 connection before it dials. An origin not yet known behaves as before: the first dial decides whether
   one HTTP/2 connection can serve all.
3. **`net.preconnect(url, opts) ! NetError`** (`std.net.95`) dials as a request does (proxy, TLS, ALPN) and leaves the
   connection idle in the pool: an HTTP/2 connection as the pool keeps them, an HTTP/1.1 one as a kept-alive
   connection. It is a no-op when the origin already has an idle connection. It sends nothing.
4. **`psl` looks labels up in three `Set[str]` built once per process** from the same embedded blobs. The generator
   emits the sets too.
5. **#1972: the handshake's arithmetic.** X25519 runs on ten limbs of 26 and 25 bits (`tls_x25519_fast.ail`, products
   and carries written out, the standard inversion chain): about 1.8 M instructions a scalar multiplication, from 14.4 M.
   The 16-limb ladder stays as `x25519_ref`, the reference for the vectors in `std_crypto_x25519_vectors`, and still
   serves Ed25519. The Montgomery multiplication of ECDSA verification is unrolled for 10 limbs (P-256) and 14 limbs
   (P-384) with the running sum in locals (`tls_ecv_mul.ail`, written by `tools/native/gen_ecv_mul.py`): about 1,400
   instructions a call, from about 3,600. The answers are unchanged.
   The P-256 multiply (and the order's) then packs its ten 28-bit limbs into four 64-bit words and multiplies with
   `u64.mul_hi`, with R = 2^256 for those two contexts: about 970 instructions a call, so a handshake's ECDSA verification
   costs about a quarter less again. Most of what remains is the carry handling of 64-bit words, which the runtime must
   compute by comparison; a representation kept in 64-bit words through the point arithmetic would save the packing too.

## Rejected alternatives

- **`TCP_CORK` or `MSG_MORE` to coalesce every write.** Linux-only, and it holds data back; `TCP_NODELAY` plus a
  one-record preface does the job on every target.
- **A per-origin connection limit (browsers use six).** A larger change in the pool with its own policy questions;
  not needed to remove the serial dials.
- **Dropping the gate altogether.** Four tasks starting together at an HTTP/2 origin would open four connections.
- **Constant-time ECDSA arithmetic for verification.** Only public values go through `ecv_*`; the signing side is a
  separate file.
- **A sorted array and binary search for the suffix list.** A set is simpler and as fast here.
- **`preconnect` returning the `Conn`.** The pool's connections are the HTTP client's; a `Conn` would be a second owner.

## Consequences

- Servers see small segments from the library sooner and more of them; the first byte of a response comes about one
  round trip after the request.
- A handshake to a P-256 chain costs about a third of the instructions it did. Further gains need a faster field
  multiplication again (the runtime has no high-half multiply, so 64-bit limbs are out) or fewer point operations.
