"""Request latency and collector pauses: AIL against C and Rust (Linux, macOS).

    python3 -I tools/perfbench/latency/run.py [-o OUT.md] [--ail ./ail] [--runs N] [--threads N] [--only a,b]
        [--gc auto,default,low-pause] [--requests N] [--conns N]

Builds each program of this directory with `ail build` (once per `--gc` mode, mem.gc.11),
`gcc -O2` and `rustc -C opt-level=3`,
runs it --runs times (default 5, AIL_THREADS=1 unless --threads), checks that the standard output
is the same for every language, and reports the median over runs of each request-time
percentile (p50, p99, p99.9) and of the worst request, the peak resident set (MB, from wait4),
the wall time, and for AIL from `gc.stats()` (mem.gc.8): the worst pause of the whole run
(`max_pause_us` has no reset, so it includes the setup before the timed loop), the total
pause time inside the timed loop, and the loop's collection count. Each program prints `lat_ns p50 A p99 B p999 C max D` on standard error.

`--gc` lists the collector modes to build AIL with (ADR 1541): `auto` is a plain `ail build`, which
picks the low-pause collector for a program that serves and the default one otherwise; `default` and
`low-pause` pass `--gc`. A CLI without `--gc` runs `auto` only and says so. `srvlat` is a server:
srvlat.ail (or its twin srvlat.c) listens on a local port and srvlat_client.c, built with gcc, sends
`--requests` requests over `--conns` connections and times each round trip; the latency is the
client's, the pause, collections and MB the server's.
Measurement only (ADR 0070).
"""
import argparse, os, re, shutil, statistics, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
# (name, argv); a server's argv is its own, the client's comes from --requests and --conns.
PROGS = [("reqlat", ["2000000", "200000"]), ("srvlat", ["200000"])]
SERVERS = {"srvlat"}
LAT = re.compile(r"lat_ns p50 (\d+) p99 (\d+) p999 (\d+) max (\d+)")
SLOW = re.compile(r"slow_5ms (\d+)")
GC = re.compile(r"gc collections (\d+) max_pause_us (\d+) pause_us (\d+)")


def run_ru(argv, env):
    """stdout, stderr, wall s, max RSS MB."""
    so, se = tempfile.TemporaryFile(), tempfile.TemporaryFile()
    t = time.time()
    p = subprocess.Popen(argv, env=env, stdout=so, stderr=se)
    _, st, ru = os.wait4(p.pid, 0)
    wall = time.time() - t
    so.seek(0)
    se.seek(0)
    if st != 0:
        raise RuntimeError("%s exited %d: %s" % (argv[0], st, se.read().decode()[-300:]))
    rss = ru.ru_maxrss / (1048576.0 if sys.platform == "darwin" else 1024.0)
    return so.read().decode(), se.read().decode(), wall, rss


def gc_modes(ail, tmp, want):
    """The modes of `want` this CLI can build: `--gc` is probed once."""
    probe = os.path.join(tmp, "probe")
    src = os.path.join(HERE, "reqlat.ail")
    r = subprocess.run([ail, "build", "--gc", "default", src, "-o", probe],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if r.returncode == 0:
        return want
    left = [m for m in want if m == "auto"]
    if left != want:
        print("note: this CLI has no --gc; running the auto mode only", file=sys.stderr)
    return left or ["auto"]


def build(name, ail, tmp, modes):
    src = os.path.join(HERE, name)
    exes = {}
    for mode in modes:
        lang = "AIL" if mode == "auto" else "AIL gc=" + mode
        o = os.path.join(tmp, "%s_ail_%s" % (name, mode))
        flags = [] if mode == "auto" else ["--gc", mode]
        subprocess.run([ail, "build"] + flags + [src + ".ail", "-o", o], check=True, stdout=subprocess.DEVNULL)
        exes[lang] = o
    if os.path.exists(src + ".c"):
        o = os.path.join(tmp, name + "_c")
        cc = "gcc" if shutil.which("gcc") else "cc"
        subprocess.run([cc, "-std=c11", "-O2", "-pthread", "-o", o, src + ".c"], check=True)
        exes["C"] = o
    if os.path.exists(src + ".rs") and shutil.which("rustc"):
        o = os.path.join(tmp, name + "_rs")
        subprocess.run(["rustc", "-C", "opt-level=3", "--edition", "2021", "-o", o, src + ".rs"], check=True)
        exes["Rust"] = o
    return exes


def run_server(server, client, env):
    """Start the server, wait for its `port N` line, run the client against it, and check that both
    give the same checksum: the client's stdout, the client's stderr with the server's appended,
    the client's wall s, and the server's peak RSS MB (from wait4)."""
    so, se = tempfile.TemporaryFile(), tempfile.TemporaryFile()
    p = subprocess.Popen(server, env=env, stdout=so, stderr=se)
    port = None
    deadline = time.time() + 60
    while port is None and time.time() < deadline:
        se.seek(0)
        m = re.search(r"port (\d+)", se.read().decode())
        if m:
            port = m.group(1)
        elif p.poll() is not None:
            break
        else:
            time.sleep(0.01)
    if port is None:
        p.kill()
        raise RuntimeError("%s did not listen" % server[0])
    try:
        out, err, wall, _ = run_ru(client(port), env)
    except Exception:
        p.kill()
        raise
    _, st, ru = os.wait4(p.pid, 0)
    so.seek(0)
    se.seek(0)
    sout, serr = so.read().decode(), se.read().decode()
    if st != 0:
        raise RuntimeError("%s exited %d: %s" % (server[0], st, serr[-300:]))
    if sout != out:
        raise RuntimeError("%s: server and client checksums differ: %r vs %r" % (server[0], sout, out))
    rss = ru.ru_maxrss / (1048576.0 if sys.platform == "darwin" else 1024.0)
    return out, err + serr, wall, rss


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o")
    ap.add_argument("--ail", default=os.path.join(ROOT, "ail"))
    ap.add_argument("--runs", type=int, default=5)
    ap.add_argument("--threads", default="1")
    ap.add_argument("--only")
    ap.add_argument("--gc", default="auto", help="collector modes for AIL, comma-separated: auto, default, low-pause")
    ap.add_argument("--requests", type=int, default=1000000, help="srvlat: requests in all")
    ap.add_argument("--conns", type=int, default=1, help="srvlat: connections, one server task each")
    a = ap.parse_args()
    only = set(a.only.split(",")) if a.only else None
    env = dict(os.environ, AIL_THREADS=a.threads)
    tmp = tempfile.mkdtemp(prefix="lat")
    modes = gc_modes(a.ail, tmp, a.gc.split(","))
    client = None
    if not only or "srvlat" in only:
        client = os.path.join(tmp, "srvlat_client")
        cc = "gcc" if shutil.which("gcc") else "cc"
        subprocess.run([cc, "-O2", "-pthread", "-o", client, os.path.join(HERE, "srvlat_client.c")], check=True)
    lines = ["| program | lang | p50 us | p99 us | p99.9 us | max us | over 5 ms | gc max pause us (whole run) | gc pause us (loop total) | collections | MB | s |",
             "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|"]
    try:
        for name, argv in PROGS:
            if only and name not in only:
                continue
            exes = build(name, a.ail, tmp, modes)
            want = None
            for lang, exe in exes.items():
                rs = []
                for _ in range(a.runs):
                    if name in SERVERS:
                        sargv = [exe] + argv + [str(a.conns)]
                        cargv = lambda port: [client, port, str(a.requests), str(a.conns)]
                        out, err, wall, rss = run_server(sargv, cargv, env)
                    else:
                        out, err, wall, rss = run_ru([exe] + argv, env)
                    if want is None:
                        want = out
                    elif out != want:
                        raise RuntimeError("%s %s: output differs: %r vs %r" % (name, lang, out, want))
                    m = LAT.search(err)
                    g = GC.search(err)
                    sl = SLOW.search(err)
                    rs.append([int(v) for v in m.groups()] + ([int(g.group(2)), int(g.group(3)), int(g.group(1))] if g else [None, None, None])
                              + [rss, wall, int(sl.group(1)) if sl else None])
                med = lambda i: statistics.median(r[i] for r in rs) if rs[0][i] is not None else None
                f = lambda v, d=1000.0, p="%.1f": (p % (v / d)) if v is not None else ""
                lines.append("| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
                    name, lang, f(med(0), 1000.0, "%.2f"), f(med(1)), f(med(2)), f(med(3), 1000.0, "%.0f"),
                    f(med(9), 1.0, "%.0f"), f(med(4), 1.0, "%.0f"), f(med(5), 1.0, "%.0f"), f(med(6), 1.0, "%.0f"),
                    f(med(7), 1.0, "%.0f"), f(med(8), 1.0, "%.2f")))
                print(lines[-1], file=sys.stderr, flush=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    text = "\n".join(lines) + "\n"
    print(text)
    if a.o:
        open(a.o, "w").write(text)


main()
