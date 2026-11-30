# 1376. IPv6 in `std.net`: lookup, literals, sockets and Happy Eyeballs

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.85-89](../spec/17-std.md), amends std.net.76
- **Issues:** #1750

## Context

`net.lookup` gave `A` records only and the native runtime had no `AF_INET6` socket, so a browser written in AIL could not
reach an IPv6-only host or a `[::1]` URL (`NotFound: can't find host '[::1]'`). Linux, macOS and Windows all need it.

## Decision

1. **Lookup API.** `lookup(host)` is unchanged (IPv4 texts). New: `lookup_v6(host)` and `lookup_all(host)` (IPv6 first). Every
   existing call is source-compatible and returns what it returned. The family choice is the function, not an argument:
   no default arguments or enum are needed, no syntax changes, and a wrong family is a name error the checker catches.
2. **Connecting** (`connect`, `connect_tls`, `get`, ...) resolves both families and races them per RFC 8305: IPv6 first,
   families alternating, 250 ms between attempts, the next at once on a failure, one overall time limit. A host where
   `socket(AF_INET6)` fails skips IPv6 without delay.
3. **Literals.** RFC 4291 text in, RFC 5952 text out. `[v6]:port` in `HOST:PORT` and URLs; `Conn.peer` and `Listener.addr`
   print `[v6]:port`. `listen` on a name stays on its IPv4 address (so `localhost` servers behave as before); `[::]` is dual
   stack (`IPV6_V6ONLY` off, also on Windows where it is on).
4. **Resolution.** `localhost` is `::1` and `127.0.0.1`. The hosts file gives all its addresses. Linux and Windows ask `AAAA`
   then `A` from the IPv4 DNS servers; macOS asks `getaddrinfo`. An answer without a record of the type is final, so a name
   with no `AAAA` does not wait.
5. **Runtime.** New file `compiler/rt/native/net_v6.ail`; an address is a triple of ints (family and two words) so no
   pointer hides in a list. Sockets get `sockaddr_in6` (28 bytes) with the right length per OS; the Winsock layer takes
   the address family.
6. websocket, sse and grpc clients parse `[v6]` authorities.

## Found on the way

The hosts-file path was built as `/etc/hososts`, so `/etc/hosts` was never read on Linux or macOS. Fixed (names in the hosts
file now resolve).

## Rejected

- `lookup(host, family)` with an enum: needs a new std enum type and default-argument rules for source compatibility.
- Making `lookup` return both families: breaks programs that parse its result as IPv4.
- Listening on `localhost` with IPv6 first: would break IPv4 clients of existing servers.
- IPv6 name servers, zone ids (`%eth0`) and UDP over IPv6: left for later (UDP stays IPv4, std.net.73).
- Parallel `A` and `AAAA` queries: sequential is simple; it costs a round trip.

## Testing

Real IPv6 sockets need a host with IPv6 (the cloud container has none): `tools/native-net/ipv6-check.sh` runs Python
listeners, `curl -6`/`-4`, a refused `::1` fall-back and the 250 ms timing against the runtime. `tests/cases/std_net_ipv6.ail`
runs anywhere. AAAA, NODATA, NXDOMAIN and CNAME answers were checked against a scripted DNS server.
