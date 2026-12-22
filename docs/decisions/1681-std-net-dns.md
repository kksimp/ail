# 1681. `std.net.dns`: a small DNS client for ACME DNS-01

- **Status:** Accepted
- **Date:** 2026-12-05 (landed; recorded after the fact on 2026-12-22)
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 — Standard library; networking
- **Spec rules:** dns.1 to dns.8 ([std-net-dns.md](../spec/std-net-dns.md))
- **Landed in:** #2353
- **Relates to:** [ADR 1539](1539-std-net-acme.md)

## Context

A wildcard certificate needs the ACME DNS-01 challenge: a TXT record is put in the zone, and the authority is told only
once the zone's servers answer it. Allium needed this and had the module on its own pin of AIL, which kept it from
pinning a commit of main.

## Decision

1. The module covers what DNS-01 needs: queries over UDP, asked again over TCP when truncated; the zone and name servers of
   a name; dynamic updates (RFC 2136) over TCP; TSIG signatures (RFC 8945) with HMAC-SHA256, 384 or 512; and `wait_txt`,
   which returns when every server answers the value.
2. The reply to a signed update must be signed with the same key and chained to the request, or the update fails.
3. `update_message` makes the message without sending it, for tests and other transports.
4. IPv4 servers only, as `std.net`'s UDP is (std.net.73).
5. It is written in AIL over `std.net`, `std.hash` and `std.crypto`. It is **unaudited** and says so.

## Checked

`tests/cases/std_net_dns.ail` runs offline and on the loopback. dnspython verified the signed update's bytes, and Allium's
end-to-end tests run queries and signed updates against a dnspython server.

## Not covered

DNSSEC, EDNS(0), IPv6 servers, prerequisites in updates, HMAC-MD5 or truncated signatures, and zone transfers.

## Rejected alternatives

None are recorded, and neither are the reasons for what is not covered.
