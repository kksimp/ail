"""Request latency and collector pauses: AIL against C and Rust (Linux, macOS).

    python3 -I tools/perfbench/latency/run.py [-o OUT.md] [--ail ./ail] [--runs N] [--threads N] [--only a,b]

Builds each program of this directory with `ail build` (twice: the default collector and
`--gc low-pause`, mem.gc.11), `gcc -O2` and `rustc -C opt-level=3`,
runs it --runs times (default 5, AIL_THREADS=1 unless --threads), checks that the standard output
is the same for every language, and reports the median over runs of each request-time
percentile (p50, p99, p99.9) and of the worst request, the peak resident set (MB, from wait4),
the wall time, and for AIL from `gc.stats()` (mem.gc.8): the worst pause of the whole run
(`max_pause_us` has no reset, so it includes the setup before the timed loop), the total
pause time inside the timed loop, and the loop's collection count. Each program prints
`lat_ns p50 A p99 B p999 C max D` on standard error.
Measurement only (ADR 0070).
"""
import argparse, os, re, shutil, statistics, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
# (name, argv)
PROGS = [("reqlat", ["2000000", "200000"])]
LAT = re.compile(r"lat_ns p50 (\d+) p99 (\d+) p999 (\d+) max (\d+)")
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


def build(name, ail, tmp):
    src = os.path.join(HERE, name)
    exes = {}
    o = os.path.join(tmp, name + "_ail")
    subprocess.run([ail, "build", src + ".ail", "-o", o], check=True, stdout=subprocess.DEVNULL)
    exes["AIL"] = o
    # The same program with the low-pause collector a server gets (mem.gc.11, ADR 1541).
    o = os.path.join(tmp, name + "_ail_lp")
    subprocess.run([ail, "build", src + ".ail", "--gc", "low-pause", "-o", o], check=True, stdout=subprocess.DEVNULL)
    exes["AIL low-pause"] = o
    if os.path.exists(src + ".c"):
        o = os.path.join(tmp, name + "_c")
        cc = "gcc" if shutil.which("gcc") else "cc"
        subprocess.run([cc, "-std=c11", "-O2", "-o", o, src + ".c"], check=True)
        exes["C"] = o
    if os.path.exists(src + ".rs") and shutil.which("rustc"):
        o = os.path.join(tmp, name + "_rs")
        subprocess.run(["rustc", "-C", "opt-level=3", "--edition", "2021", "-o", o, src + ".rs"], check=True)
        exes["Rust"] = o
    return exes


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o")
    ap.add_argument("--ail", default=os.path.join(ROOT, "ail"))
    ap.add_argument("--runs", type=int, default=5)
    ap.add_argument("--threads", default="1")
    ap.add_argument("--only")
    a = ap.parse_args()
    only = set(a.only.split(",")) if a.only else None
    env = dict(os.environ, AIL_THREADS=a.threads)
    tmp = tempfile.mkdtemp(prefix="lat")
    lines = ["| program | lang | p50 us | p99 us | p99.9 us | max us | gc max pause us (whole run) | gc pause us (loop total) | collections | MB | s |",
             "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|"]
    try:
        for name, argv in PROGS:
            if only and name not in only:
                continue
            exes = build(name, a.ail, tmp)
            want = None
            for lang, exe in exes.items():
                rs = []
                for _ in range(a.runs):
                    out, err, wall, rss = run_ru([exe] + argv, env)
                    if want is None:
                        want = out
                    elif out != want:
                        raise RuntimeError("%s %s: output differs: %r vs %r" % (name, lang, out, want))
                    m = LAT.search(err)
                    g = GC.search(err)
                    rs.append([int(v) for v in m.groups()] + ([int(g.group(2)), int(g.group(3)), int(g.group(1))] if g else [None, None, None]) + [rss, wall])
                med = lambda i: statistics.median(r[i] for r in rs) if rs[0][i] is not None else None
                f = lambda v, d=1000.0, p="%.1f": (p % (v / d)) if v is not None else ""
                lines.append("| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
                    name, lang, f(med(0), 1000.0, "%.2f"), f(med(1)), f(med(2)), f(med(3), 1000.0, "%.0f"),
                    f(med(4), 1.0, "%.0f"), f(med(5), 1.0, "%.0f"), f(med(6), 1.0, "%.0f"), f(med(7), 1.0, "%.0f"),
                    f(med(8), 1.0, "%.2f")))
                print(lines[-1], file=sys.stderr, flush=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    text = "\n".join(lines) + "\n"
    print(text)
    if a.o:
        open(a.o, "w").write(text)


main()
