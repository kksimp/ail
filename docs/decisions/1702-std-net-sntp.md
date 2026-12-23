# 1702. `std.net.sntp`: the time from a time server

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 — Standard library; networking
- **Spec rules:** sntp.1 to sntp.4 ([std-net-sntp.md](../spec/std-net-sntp.md))
- **Relates to:** [ADR 1239](1239-udp-sockets-and-name-lookup.md), [ADR 1681](1681-std-net-dns.md)

## Context

A program that hands out rewards for time passed (kksimp/ail#2905) needs a UTC time that setting the local clock back
does not change. `net.udp` is enough to write SNTP, but it is small, general and easy to get subtly wrong (accepting any
datagram, the 2036 era, a kiss-of-death reply).

## Decision

1. A module written in AIL over `std.net`, as `std.net.dns` is: `sntp.query` and `sntp.median`. The issue asked for
   `net.sntp`; a module keeps the built-in `net` small and needs no checker or runtime entry.
2. The request's timestamp is random and the reply must repeat it and come from the address asked.
3. `median` needs more than half of the servers, so one wrong or silent server of three does not decide.
4. Servers are asked one after another, so the call takes at most `timeout_ms` for each.

## Not covered

NTS (RFC 8915) or symmetric-key authentication, the full NTP filtering of several samples, IPv6 servers and leap
second warnings. There is no default server list: which third party a program contacts is the program's choice.

## Rejected alternatives

- A `std.test` stub for the time: a server in the test on the loopback needs no new API.
- The local clock as the request's timestamp, as RFC 4330 writes it: it is predictable, so easier to forge, and leaks
  the local time.
