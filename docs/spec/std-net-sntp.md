# Standard library: `std.net.sntp`

Chapter key: `sntp`

> **Status:** Drafted. Implemented in AIL (`std/net/sntp.ail`; ADR 1702) over `std.net`, `std.time` and `std.crypto`.
> Tested on the loopback against a server written in the test (`tests/cases/std_net_sntp.ail`); not yet run against a
> public time server.

The time from a time server (SNTP, RFC 4330), for a program that can't trust the local clock. `use std.net.sntp` is
always written; the module is used as `sntp`. IPv4 servers only, as UDP is (std.net.73).

```ail norun rules=sntp.1,sntp.4
use std.net.sntp

fn main() !
    t := sntp.median(["time.cloudflare.com", "time.google.com", "pool.ntp.org"], 2000)?
    print("{t.unix_ms} (the local clock is off by {t.offset_ms} ms)")
```

**sntp.1** — `query(server, timeout_ms) SntpTime ! SntpError` sends one version 4 client request to `server` (`host:port`,
or `host` for port 123; the first IPv4 address of the host) and waits up to `timeout_ms` milliseconds for the reply.
`SntpTime { unix_ms int, delay_ms int, offset_ms int, stratum int, server str }`: `unix_ms` is the server's transmit time
as Unix milliseconds; `delay_ms` is the round trip less the server's own time, never negative; `offset_ms` is how far the
server is ahead of `time.now_ms()` (RFC 4330 section 5); `server` is the `ip:port` asked. A timestamp whose seconds have
the top bit clear belongs to the era that starts in 2036.

**sntp.2** — The request's transmit timestamp is 8 random bytes, not the clock. A datagram is the reply only when it comes
from the address asked, holds at least 48 bytes, has mode 4 and repeats those bytes as its originate timestamp; any other
datagram is ignored and the wait goes on. So a sender off the path, who can't see the request, can't make up the answer.

**sntp.3** — `query` fails with `SntpError { message str }` when no reply comes in time, when the name or the network
fails, when the server refuses (stratum 0, with its kiss code), says it is not synchronised (leap indicator 3 or stratum
above 15) or sends no transmit time. SNTP has no signatures: someone who controls the path can give any time.

**sntp.4** — `median(servers, timeout_ms) SntpTime ! SntpError` asks each server in turn and returns the answer with the
median `offset_ms` (of an even number, the higher of the middle two). More than half of the servers must answer, else it
fails; with three servers, one that is wrong or silent does not decide the time.
