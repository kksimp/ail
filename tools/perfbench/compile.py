"""Compile time of the perfbench programs: AIL against gcc, clang and rustc (Linux, macOS).

    python3 -I tools/perfbench/compile.py [-o OUT.md] [--json OUT.json] [--ail ./ail] [--only a,b] [--runs N]

For each program with C and Rust twins, wall milliseconds (best of --runs, default 3) of:

- check: `ail check`, `gcc -fsyntax-only`, `rustc --emit=metadata` (the agent's edit loop);
- cold: `ail build` with an empty build cache (AIL_CACHE_DIR), `gcc -O2`, `clang -O2`,
  `rustc -C opt-level=3` (the flags of mem.py and docs/benchmarks.md);
- cached: `ail build` again with nothing changed (a cache hit), `rustc` with `-C incremental`
  and nothing changed;
- edit: one comment line appended to the source, then built again: `ail build` (same cache),
  `rustc -C incremental` (its cache warm from the build before the edit). A C file is one
  translation unit, so its edit build is its cold build.

Lines are non-blank, non-comment source lines; `lines/s` is them per second of the cold build. Measurement only (ADR 0070).
"""
import argparse, json, os, shutil, statistics, subprocess, sys, tempfile, time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
P = os.path.join(ROOT, "tools", "perfbench")
PROGS = [("collatz", "programs"), ("nbody", "programs"), ("spectralnorm", "programs"),
         ("mandelbrot", "programs"), ("fannkuch", "programs"), ("binarytrees", "programs"),
         ("fasta", "programs"), ("wordfreq", "programs"), ("matmul", "programs"), ("sieve", "programs"),
         ("lzr", "big"), ("vm", "big"), ("raytrace", "big"), ("matmul1400", "big")]
COMMENT = {".ail": "#", ".c": "//", ".rs": "//"}


def sloc(path):
    c = COMMENT[os.path.splitext(path)[1]]
    n = 0
    for line in open(path, encoding="utf-8"):
        s = line.strip()
        if s and not s.startswith(c):
            n += 1
    return n


def timed(argv, env=None, cwd=None):
    t = time.perf_counter()
    p = subprocess.run(argv, env=env, cwd=cwd, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                       stderr=subprocess.PIPE)
    ms = (time.perf_counter() - t) * 1000.0
    if p.returncode != 0:
        raise RuntimeError("%s: exit %d: %s" % (" ".join(argv), p.returncode, p.stderr.decode()[-400:]))
    return ms


def best(fn, runs):
    xs = [fn() for _ in range(runs)]
    return {"min": round(min(xs), 1), "median": round(statistics.median(xs), 1)}


def edited(src, tmp, tag):
    """A copy of `src` in `tmp` with one comment line appended (the same name, so imports resolve
    the same way for a single-file program)."""
    d = os.path.join(tmp, tag)
    os.makedirs(d, exist_ok=True)
    dst = os.path.join(d, os.path.basename(src))
    text = open(src, encoding="utf-8").read()
    if not text.endswith("\n"):
        text += "\n"
    with open(dst, "w", encoding="utf-8") as f:
        f.write(text + COMMENT[os.path.splitext(src)[1]] + " edit " + tag + "\n")
    return dst


def measure(name, d, ail, runs, tmp):
    base = os.path.join(P, d, name)
    out = os.path.join(tmp, "out")
    row = {"lines": {}}
    env0 = dict(os.environ)

    # AIL
    a = base + ".ail"
    row["lines"]["AIL"] = sloc(a)
    row["AIL check"] = best(lambda: timed([ail, "check", a]), runs)

    def ail_cold():
        cache = tempfile.mkdtemp(prefix="cc-", dir=tmp)
        try:
            return timed([ail, "build", a, "-o", out], env=dict(env0, AIL_CACHE_DIR=cache))
        finally:
            shutil.rmtree(cache, ignore_errors=True)
    row["AIL cold"] = best(ail_cold, runs)
    cache = tempfile.mkdtemp(prefix="cw-", dir=tmp)
    envc = dict(env0, AIL_CACHE_DIR=cache)
    timed([ail, "build", a, "-o", out], env=envc)
    row["AIL cached"] = best(lambda: timed([ail, "build", a, "-o", out], env=envc), runs)
    k = [0]

    def ail_edit():
        k[0] += 1
        return timed([ail, "build", edited(a, tmp, "a%d" % k[0]), "-o", out], env=envc)
    row["AIL edit"] = best(ail_edit, runs)
    shutil.rmtree(cache, ignore_errors=True)

    # C
    c = base + ".c"
    row["lines"]["C"] = sloc(c)
    row["C check"] = best(lambda: timed(["gcc", "-std=c11", "-fsyntax-only", c]), runs)
    for cc in ("gcc", "clang"):
        if shutil.which(cc):
            row[cc + " cold"] = best(lambda: timed([cc, "-std=c11", "-O2", "-ffp-contract=off", "-o", out, c, "-lm"]), runs)

    # Rust
    r = base + ".rs"
    if shutil.which("rustc"):
        row["lines"]["Rust"] = sloc(r)
        rflags = ["rustc", "-C", "opt-level=3", "--edition", "2021", "-o", out]
        row["Rust check"] = best(lambda: timed(["rustc", "--edition", "2021", "--emit=metadata", "-o",
                                                os.path.join(tmp, "m.rmeta"), r]), runs)
        row["rustc cold"] = best(lambda: timed(rflags + [r]), runs)
        inc = tempfile.mkdtemp(prefix="ri-", dir=tmp)
        timed(rflags + ["-C", "incremental=" + inc, r])
        row["rustc cached"] = best(lambda: timed(rflags + ["-C", "incremental=" + inc, r]), runs)

        def rs_edit():
            k[0] += 1
            src = edited(r, tmp, "r%d" % k[0])
            # Warm the incremental cache from the unedited source, then time the edited build.
            timed(rflags + ["-C", "incremental=" + inc, r])
            return timed(rflags + ["-C", "incremental=" + inc, src])
        row["rustc edit"] = best(rs_edit, runs)
        shutil.rmtree(inc, ignore_errors=True)
    return row


COLS = [("check", ["AIL check", "C check", "Rust check"]),
        ("cold", ["AIL cold", "gcc cold", "clang cold", "rustc cold"]),
        ("cached", ["AIL cached", "rustc cached"]),
        ("edit", ["AIL edit", "rustc edit"])]


def table(rows):
    heads = [k for _, ks in COLS for k in ks]
    lines = ["| program | lines AIL/C/Rust | " + " | ".join(h + " ms" for h in heads) + " | AIL cold / gcc | AIL lines/s | gcc lines/s |",
             "|---|---|" + "---:|" * (len(heads) + 3)]
    tot = {}
    for name, row in rows:
        ln = "/".join(str(row["lines"].get(l, "")) for l in ("AIL", "C", "Rust"))
        cells = []
        for h in heads:
            v = row.get(h)
            cells.append("%.0f" % v["min"] if v else "")
            if v:
                tot.setdefault(h, []).append(v["min"])
        ratio = "%.1f" % (row["AIL cold"]["min"] / row["gcc cold"]["min"]) if "gcc cold" in row else ""
        akl = "%.0f" % (1000.0 * row["lines"]["AIL"] / row["AIL cold"]["min"])
        gkl = "%.0f" % (1000.0 * row["lines"]["C"] / row["gcc cold"]["min"]) if "gcc cold" in row else ""
        lines.append("| %s | %s | %s | %s | %s | %s |" % (name, ln, " | ".join(cells), ratio, akl, gkl))
    if rows:
        meds = ["%.0f" % statistics.median(tot[h]) if h in tot else "" for h in heads]
        lines.append("| median | | %s | | | |" % " | ".join(meds))
    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o")
    ap.add_argument("--json")
    ap.add_argument("--ail", default=os.path.join(ROOT, "ail"))
    ap.add_argument("--only")
    ap.add_argument("--runs", type=int, default=3)
    a = ap.parse_args()
    only = set(a.only.split(",")) if a.only else None
    tmp = tempfile.mkdtemp(prefix="ctime")
    rows = []
    try:
        for name, d in PROGS:
            if only and name not in only:
                continue
            try:
                row = measure(name, d, a.ail, a.runs, tmp)
            except Exception as e:
                print("skip", name, e, file=sys.stderr)
                continue
            rows.append((name, row))
            print(name, {k: v["min"] for k, v in row.items() if k != "lines"}, file=sys.stderr, flush=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    text = table(rows)
    print(text)
    if a.o:
        open(a.o, "w").write(text)
    if a.json:
        json.dump({n: r for n, r in rows}, open(a.json, "w"), indent=1)


main()
