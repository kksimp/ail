#!/usr/bin/env python3
"""#2224 benchmark client (ADR 1516): drives tools/native-net/park/server.ail.

Rows, after Allium's (one task per connection):
  idle N       N keep-alive connections, each sends `hi` once a second for D seconds:
               p50/p99 latency, server RSS and RSS per connection.
  slow S C     S slowloris clients hold a half-sent line while C clients send `hi` in a
               loop for D seconds: requests per second and p99 (run with S=0 to compare).
  proxy P      P connections each send `up` (the upstream answers after 1 s): time until
               all are answered.
Prints one line per row: `row ... key=value ...`. A request or connect that takes over
10 s (30 s for `up`) counts as an error; a row that cannot connect at all exits non-zero.
"""
import asyncio
import subprocess
import sys
import time


def rss_kb(pid):
    """The server's resident and peak resident KB: /proc on Linux, `ps` elsewhere (no peak there)."""
    try:
        out = {}
        with open(f"/proc/{pid}/status") as f:
            for line in f:
                if line.startswith(("VmRSS:", "VmHWM:")):
                    out[line.split(":")[0]] = int(line.split()[1])
        return out
    except FileNotFoundError:
        kb = int(subprocess.run(["ps", "-o", "rss=", "-p", str(pid)], capture_output=True, text=True).stdout.split()[0])
        return {"VmRSS": kb, "VmHWM": kb}


def pct(xs, p):
    if not xs:
        return float("nan")
    xs = sorted(xs)
    return xs[min(len(xs) - 1, int(len(xs) * p))]


async def connect(port, n):
    conns = []
    for i in range(n):
        conns.append(await asyncio.wait_for(asyncio.open_connection("127.0.0.1", port), LIMIT))
        if i % 500 == 499:
            await asyncio.sleep(0)
    return conns


LIMIT = 10  # seconds a request or a connect may take before it counts as an error


async def ask(r, w, line, limit=LIMIT):
    t = time.perf_counter()
    w.write(line)
    await w.drain()
    got = await asyncio.wait_for(r.readline(), limit)
    if not got:
        raise ConnectionError("closed")
    return time.perf_counter() - t


async def idle(port, pid, n, secs):
    base = rss_kb(pid)["VmRSS"]
    conns = await connect(port, n)
    lat, errs = [], 0

    async def one(r, w, i):
        nonlocal errs
        await asyncio.sleep((i % 1000) / 1000)  # spread the sends over the second
        end = time.perf_counter() + secs
        while time.perf_counter() < end:
            t0 = time.perf_counter()
            try:
                lat.append(await ask(r, w, b"hi\n"))
            except Exception:
                errs += 1
                return
            await asyncio.sleep(max(0, 1 - (time.perf_counter() - t0)))

    await asyncio.gather(*(one(r, w, i) for i, (r, w) in enumerate(conns)))
    mem = rss_kb(pid)
    for _, w in conns:
        w.close()
    print(f"row idle conns={n} secs={secs} requests={len(lat)} errors={errs} "
          f"p50_ms={pct(lat, .5) * 1e3:.2f} p99_ms={pct(lat, .99) * 1e3:.2f} "
          f"rss_mb={mem['VmRSS'] / 1024:.1f} peak_mb={mem['VmHWM'] / 1024:.1f} "
          f"kb_per_conn={(mem['VmRSS'] - base) / n:.1f}", flush=True)


async def slow(port, pid, s, c, secs):
    holders = await connect(port, s)
    for _, w in holders:
        w.write(b"h")  # a line that never ends
    lat, errs = [], 0
    end = time.perf_counter() + secs

    async def one():
        nonlocal errs
        try:
            r, w = await asyncio.wait_for(asyncio.open_connection("127.0.0.1", port), LIMIT)
        except Exception:
            errs += 1
            return
        while time.perf_counter() < end:
            try:
                lat.append(await ask(r, w, b"hi\n"))
            except Exception:
                errs += 1
                return
        w.close()

    t = time.perf_counter()
    await asyncio.gather(*(one() for _ in range(c)))
    took = time.perf_counter() - t
    for _, w in holders:
        w.close()
    print(f"row slow slowloris={s} clients={c} secs={secs} requests={len(lat)} errors={errs} "
          f"rps={len(lat) / took:.0f} p50_ms={pct(lat, .5) * 1e3:.2f} "
          f"p99_ms={pct(lat, .99) * 1e3:.2f} rss_mb={rss_kb(pid)['VmRSS'] / 1024:.1f}", flush=True)


async def proxy(port, pid, p):
    conns = await connect(port, p)
    t = time.perf_counter()
    done = []

    async def one(r, w):
        await ask(r, w, b"up\n", 30)
        done.append(time.perf_counter() - t)

    res = await asyncio.gather(*(one(r, w) for r, w in conns), return_exceptions=True)
    errs = sum(1 for x in res if isinstance(x, Exception))
    for _, w in conns:
        w.close()
    print(f"row proxy requests={p} errors={errs} all_done_s={max(done or [0]):.2f} "
          f"p50_s={pct(done, .5):.2f} rss_mb={rss_kb(pid)['VmRSS'] / 1024:.1f}", flush=True)


def main():
    port, pid, row = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
    nums = [int(x) for x in sys.argv[4:]]
    if row == "idle":
        asyncio.run(idle(port, pid, nums[0], nums[1]))
    elif row == "slow":
        asyncio.run(slow(port, pid, nums[0], nums[1], nums[2]))
    elif row == "proxy":
        asyncio.run(proxy(port, pid, nums[0]))
    else:
        sys.exit(f"unknown row {row}")


if __name__ == "__main__":
    main()
