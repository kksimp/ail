# Standard library: `std.net.dns`

Chapter key: `dns`

> **Status:** Drafted. Implemented in AIL (`std/net/dns.ail`; ADR 1681) over `std.net`, `std.hash` and `std.crypto`.
> Tested offline and on the loopback (`tests/cases/std_net_dns.ail`); the
> signed update bytes were checked with dnspython's TSIG verification, and
> Allium's DNS-01 tests run queries and signed updates against a dnspython
> server. **Unaudited:** the message and signature code is in-house and has
> had no outside review.

A small DNS client, written for ACME DNS-01 challenges: put a TXT record in
place with a dynamic update, then check that the zone's servers answer it.
`use std.net.dns` is always written; the module is used as `dns`. IPv4
servers only, as UDP is (std.net.73).

```ail norun rules=dns.4,dns.5,dns.6,dns.7
use std.net.dns

fn main() !
    secret := bytes.from_base64("c2VjcmV0") else return
    key := dns.Tsig(name: "acme-key", algorithm: "hmac-sha256", secret: secret)
    name := "_acme-challenge.example.com"
    zone := dns.zone_of("192.0.2.53", name, 3000)?
    rec := dns.Record(name: name, kind: dns.TXT, ttl: 60, data: dns.txt_data("token"))
    dns.update("192.0.2.53", zone, [dns.Change.Add(rec)], key, 5000)?
    dns.wait_txt(["192.0.2.53"], name, "token", 120000, 2000)?
```

**dns.1** — The record types `A` (1), `NS` (2), `CNAME` (5), `SOA` (6),
`TXT` (16) and `AAAA` (28), and the classes `IN` (1), `NONE` (254) and `ANY`
(255), are `int` constants. Any other type is written as its number.

**dns.2** — Every failing call fails with `DnsError { rcode int, message
str }`. `rcode` is the server's response code (RFC 1035 4.1.1, RFC 2136 2.2,
RFC 8945 5.3: 2 SERVFAIL, 3 NXDOMAIN, 5 REFUSED, 9 NOTAUTH, 16 BADSIG, ...),
or -1 when no usable answer came: a network error, a timeout, a malformed
reply or a reply to another query. `rcode_name(c)` names a code.

**dns.3** — `Record { name str, kind int, class int = 1, ttl int = 0, data
bytes }` is one resource record; `data` is its wire data, with the names in
NS, CNAME, SOA, PTR, MX, SRV and DNAME data written out uncompressed. `r.text()` joins the strings of a
TXT record; `r.ip()` is an A record's address as text, else "".
`txt_data(s)` is the wire data of a TXT record holding `s`, cut into strings
of at most 255 bytes.

**dns.4** — `query(server, name, kind, ms) Answer ! DnsError` asks `server`
(`host:port`, or `host` for port 53) over UDP with a fresh random id and
waits up to `ms` milliseconds; a datagram with another id, from another port
(or, for a server given as an IPv4 literal, another address) or repeating
another question is ignored. A
truncated answer (TC) is asked again over TCP (RFC 7766). `Answer { rcode,
authoritative, answers, authority }`; any response code other than NOERROR
and NXDOMAIN fails. `zone_of(server, name, ms)` is the owner of the SOA
record the server gives for `name` or the nearest name above it.
`name_servers(server, zone, ms)` lists the IPv4 addresses of the zone's NS
records, resolved through the same server.

**dns.5** — `update(server, zone, changes, key, ms) ! DnsError` sends a
dynamic update (RFC 2136) of `zone` over TCP. A `Change` is `Add(rec)`,
`Delete(rec)` (that record only: class NONE) or `DeleteAll(name, kind)` (the
whole set: class ANY). There are no prerequisites. A response code other
than 0 fails.

**dns.6** — Unless `key.name` is "", the update carries a TSIG signature
(RFC 8945) with `Tsig { name, algorithm = "hmac-sha256", secret bytes }`;
the algorithms are `hmac-sha256`, `hmac-sha384` and `hmac-sha512`, with a
fudge of 300 seconds. A successful reply to a signed update must itself be
signed with the same key, chained to the request's MAC, within the fudge;
otherwise `update` fails (16 BADSIG or 18 BADTIME, or -1 when unsigned).
`update_message(zone, changes, key, id, now)` is the message `update` would
send with that id and time, for tests and other transports.

**dns.7** — `wait_txt(servers, name, value, ms, step_ms) ! DnsError` asks
each server for the TXT records of `name` every `step_ms` until all of them
answer `value`, and fails after `ms`.

**dns.8** — `wire_name(name)` is a name in wire form, uncompressed, with a
trailing dot optional; an empty label, a label over 63 bytes or a name over
255 bytes fails. Names in messages are sent as written; TSIG key and
algorithm names are lower-cased (RFC 8945 4.3.3).

## Not covered

DNSSEC, EDNS(0), IPv6 servers, prerequisites in updates, TSIG with
HMAC-MD5 or truncated MACs, and zone transfers.
