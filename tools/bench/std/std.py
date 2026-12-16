#!/usr/bin/env python3
"""Everyday-ops and std-module benchmark: AIL against C, Rust, Go and Python twins.

Measurement only (ADR 0070). Each program in tools/bench/std/programs/ has an AIL version and twins
NAME.c, NAME.rs, NAME.fx.rs (Rust with the FxHash hasher, map programs only), NAME.go and NAME.py.
Every twin prints the same bytes: a column whose output differs from the reference is DIFF and left out
of the ratios. A missing twin reads "no twin".

  python3 tools/bench/std/std.py                    # all programs, 5 runs
  python3 tools/bench/std/std.py --runs 3 json_big str_lines
  python3 tools/bench/std/std.py --scale 0.1        # smaller sizes, for a smoke run
  python3 tools/bench/std/std.py --md OUT.md --json OUT.json

Sizes: NAME.args holds the size argument; NAME.data ("KIND SIZE") names an input file that the harness
generates once per size (deterministic, see gen_*) and passes as the last argument. --scale multiplies both.

Builds: AIL `ail build`; C `gcc -O2` plus NAME.cflags, where `@yyjson` and `@pcre2` expand to the libraries
run.sh fetches or finds; Rust through one cargo project (rust/Cargo.toml: serde_json, regex, rustc-hash,
csv, url, flate2; release profile); Go `go build`; Python `python3 -I`. Libraries are benchmark-only.

Columns: wall seconds (median) and peak RSS (MB, max over runs) for ail (default threads), ail1t
(AIL_THREADS=1), c, rust, rustfx, go, python. Ratios are ail1t / X on the best run, below 1 means AIL is
faster or smaller. Run it on a quiet machine (load below 3).
"""
import argparse, importlib.util, json, os, platform, shutil, statistics, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
PROGS = os.path.join(HERE, "programs")
DEPS = os.environ.get("STD_BENCH_DEPS", os.path.join(HERE, "out", "deps"))
spec = importlib.util.spec_from_file_location("race", os.path.join(HERE, "..", "..", "perfbench", "race.py"))
race = importlib.util.module_from_spec(spec)
spec.loader.exec_module(race)

COLS = ["ail", "ail1t", "c", "rust", "rustfx", "go", "python"]
VS = ["c", "rust", "rustfx", "go", "python"]


# ---------------------------------------------------------------- running

def run_once(cmd, timeout, env=None):
    """(wall seconds, None, stdout) of one run, or (None, None, reason): hosts without wait4."""
    t0 = time.perf_counter()
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL,
                         env=dict(os.environ, **env) if env else None)
    try:
        out, _ = p.communicate(timeout=timeout)
    except subprocess.TimeoutExpired:
        p.kill()
        p.communicate()
        return None, None, "timeout"
    dt = time.perf_counter() - t0
    if p.returncode != 0:
        return None, None, "exit %d" % p.returncode
    return dt, None, out


RUNRSS = None


def run_rss(cmd, timeout, env=None):
    """Like run_once, through the runrss launcher: its fork is small, so ru_maxrss is the child's own peak."""
    if RUNRSS is None:
        return run_once(cmd, timeout, env)
    p = subprocess.Popen([RUNRSS] + cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, stdin=subprocess.DEVNULL,
                         env=dict(os.environ, **env) if env else None)
    try:
        out, err = p.communicate(timeout=timeout)
    except subprocess.TimeoutExpired:
        p.kill()
        p.communicate()
        return None, None, "timeout"
    try:
        dt, rss, code = err.decode().strip().splitlines()[-1].split()
    except (ValueError, IndexError):
        return None, None, "runrss"
    if code != "0":
        return None, None, "exit %s" % code
    return float(dt), int(rss), out


def build_runrss(tmp):
    cc = shutil.which("gcc") or shutil.which("cc")
    out = os.path.join(tmp, "runrss")
    if cc and subprocess.run([cc, "-O2", "-o", out, os.path.join(HERE, "runrss.c")]).returncode == 0:
        return out
    return None


def measure(cmd, runs, timeout, env=None):
    times, rss, out = [], [], None
    for _ in range(runs):
        dt, r, o = run_rss(cmd, timeout, env)
        if dt is None:
            return {"err": o}
        times.append(dt)
        if r is not None:
            rss.append(r)
        out = o
    return {"min": min(times), "med": statistics.median(times), "max": max(times),
            "rss": max(rss) if rss else None, "out": out}


# ---------------------------------------------------------------- input data
# Every generator is a pure function of its size, so every twin and every host reads the same bytes.

class Lcg:
    def __init__(self, seed):
        self.s = seed

    def next(self):
        self.s = (self.s * 1103515245 + 12345) % 2147483648
        return self.s >> 8


WORDS = ["the", "of", "and", "to", "in", "is", "that", "for", "it", "with", "as", "was", "on", "be", "at",
         "by", "this", "had", "not", "are", "but", "from", "or", "have", "an", "they", "which", "one", "you",
         "were", "her", "all", "she", "there", "would", "their", "we", "him", "been", "has", "when", "who",
         "will", "more", "no", "if", "out", "so", "said", "what", "up", "its", "about", "into", "than", "them",
         "can", "only", "other", "new", "some", "could", "time", "these", "two", "may", "then", "do", "first",
         "any", "my", "now", "such", "like", "our", "over", "man", "me", "even", "most", "made", "after",
         "also", "did", "many", "before", "must", "through", "back", "years", "where", "much", "your", "way",
         "apple", "banana", "cherry", "hello", "helloworld", "hellos", "weather", "together", "other"]
NAMES = ["Alice", "Bob", "Carol", "Dave", "Erin", "Frank", "Grace", "Heidi", "Ivan", "Judy", "Mallory", "Oscar"]
DOMAINS = ["example", "mail", "post", "inbox", "corp"]
UNI = ["é", "ü", "ñ", "ж", "щ", "λ", "π", "中", "文", "日本", "한국", "→", "€", "😀", "🚀"]


def gen_text(path, size):
    """ASCII prose: lines of 4 to 14 tokens (words, numbers, `Name 123`, e-mail addresses); a quarter
    of the lines carry leading and trailing spaces."""
    r = Lcg(7)
    out, n = [], 0
    while n < size:
        toks = []
        for _ in range(4 + r.next() % 11):
            k = r.next() % 20
            if k < 14:
                toks.append(WORDS[r.next() % len(WORDS)])
            elif k < 16:
                toks.append(str(r.next() % 100000))
            elif k < 18:
                toks.append("%s %d" % (NAMES[r.next() % len(NAMES)], r.next() % 1000))
            else:
                toks.append("%s%d@%s.%s" % (WORDS[r.next() % len(WORDS)], r.next() % 100,
                                            DOMAINS[r.next() % len(DOMAINS)], "org" if r.next() % 3 == 0 else "com"))
        line = " ".join(toks)
        if r.next() % 4 == 0:
            line = "  " + line + " "
        out.append(line)
        n += len(line) + 1
    open(path, "w", newline="\n").write("\n".join(out) + "\n")


def gen_utf8(path, size):
    """Text with about one non-ASCII character (2 to 4 bytes) in eight."""
    r = Lcg(11)
    out, n = [], 0
    while n < size:
        toks = []
        for _ in range(4 + r.next() % 11):
            if r.next() % 3 == 0:
                w = WORDS[r.next() % len(WORDS)]
                toks.append(w[:1] + UNI[r.next() % len(UNI)] + w[1:])
            else:
                toks.append(WORDS[r.next() % len(WORDS)])
        line = " ".join(toks)
        out.append(line)
        n += len(line.encode()) + 1
    open(path, "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")


def gen_nums(path, size):
    """Lines `INT FLOAT`: an int in -10^9..10^9 and a float with three decimals."""
    r = Lcg(13)
    out, n = [], 0
    while n < size:
        a = r.next() * 37 % 2000000001 - 1000000000
        b = r.next() % 2000000 - 1000000
        line = "%d %d.%03d" % (a, b // 1000 if b >= 0 else -((-b) // 1000), abs(b) % 1000)
        if b < 0 and b // 1000 == 0 and -((-b) // 1000) == 0:
            line = "%d -0.%03d" % (a, abs(b) % 1000)
        out.append(line)
        n += len(line) + 1
    open(path, "w", newline="\n").write("\n".join(out) + "\n")


def json_record(r, i):
    # Keys in byte order and no characters that need escaping, so every library writes the same text back.
    score = r.next() % 100000 + (1 + r.next() % 3) * 0.25
    tags = ",".join('"%s"' % WORDS[r.next() % len(WORDS)] for _ in range(r.next() % 4))
    return ('{"active":%s,"id":%d,"name":"%s %s","score":%s,"tags":[%s],"where":{"x":%d,"y":%d}}'
            % ("true" if r.next() % 2 else "false", i, NAMES[r.next() % len(NAMES)],
               WORDS[r.next() % len(WORDS)], repr(score), tags, r.next() % 1000 - 500, r.next() % 1000))


def gen_json(path, size):
    """One document `{"count":N,"items":[...],"source":"..."}` of records."""
    r = Lcg(17)
    items, n, i = [], 0, 0
    while n < size:
        s = json_record(r, i)
        items.append(s)
        n += len(s) + 1
        i += 1
    open(path, "w", newline="\n").write('{"count":%d,"items":[%s],"source":"stdbench"}' % (i, ",".join(items)))


def gen_ndjson(path, size):
    """One small object a line: `{"id":..,"kind":"..","price":..,"qty":..}`."""
    r = Lcg(19)
    out, n, i = [], 0, 0
    kinds = ["book", "food", "tool", "toy", "game"]
    while n < size:
        line = '{"id":%d,"kind":"%s","price":%d.%02d,"qty":%d}' % (
            i, kinds[r.next() % 5], r.next() % 500, (r.next() % 4) * 25, 1 + r.next() % 20)
        out.append(line)
        n += len(line) + 1
        i += 1
    open(path, "w", newline="\n").write("\n".join(out) + "\n")


def gen_tree(path, nfiles):
    """A directory tree of NFILES files, 8 to 4 KiB each, in nested directories 4 deep."""
    r = Lcg(23)
    os.makedirs(path)
    for i in range(nfiles):
        d = os.path.join(path, "d%d" % (i % 7), "e%d" % (i % 13), "f%d" % (i % 5))
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, "file%06d.txt" % i), "wb") as f:
            f.write(b"x" * (8 + r.next() % 4089))


GENERATORS = {"text": gen_text, "utf8": gen_utf8, "nums": gen_nums, "json": gen_json, "ndjson": gen_ndjson,
              "tree": gen_tree}


def data_path(name, scale, cache):
    f = os.path.join(PROGS, name + ".data")
    if not os.path.isfile(f):
        return None
    kind, size = open(f).read().split()
    size = max(1, int(int(size) * scale))
    path = os.path.join(cache, "%s-%d" % (kind, size))
    if not os.path.exists(path):
        tmp = path + ".part"
        shutil.rmtree(tmp, ignore_errors=True)
        if os.path.isfile(tmp):
            os.remove(tmp)
        GENERATORS[kind](tmp, size)
        os.rename(tmp, path)
    return path


def sized(name, scale):
    a = race.size_args(os.path.join(PROGS, name + ".ail"))
    return [str(max(1, int(int(x) * scale))) if x.isdigit() else x for x in a]


# ---------------------------------------------------------------- builds

def expand_cflags(words):
    out = []
    for w in words:
        if w == "@yyjson":
            src = os.path.join(DEPS, "yyjson", "src")
            out += ["-I", src, os.path.join(src, "yyjson.c")]
        elif w == "@pcre2":
            cfg = shutil.which("pcre2-config")
            if cfg:
                out += subprocess.run([cfg, "--cflags", "--libs8"], stdout=subprocess.PIPE,
                                      text=True).stdout.split()
            else:
                out += ["-lpcre2-8"]
        else:
            out.append(w)
    return out


def build_c(src, tmp):
    flags = []
    f = src[:-2] + ".cflags"
    if os.path.isfile(f):
        flags = expand_cflags(open(f).read().split())
    out = os.path.join(tmp, "c-" + os.path.basename(src)[:-2])
    cc = shutil.which("gcc") or shutil.which("cc")
    p = subprocess.run([cc, "-O2", "-ffp-contract=off", "-I", os.path.join(PROGS, "c"), "-o", out, src]
                       + flags + ["-lm"], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if p.returncode != 0:
        sys.stderr.write("  c build failed: %s\n%s\n" % (src, p.stderr[-2000:]))
        return None
    return out


def build_rust_all(names, tmp):
    """Builds every NAME.rs and NAME.fx.rs of `names` as bins of one cargo project; {file: exe}."""
    if not shutil.which("cargo"):
        return {}
    srcs = []
    for n in names:
        for suf in (".rs", ".fx.rs"):
            s = os.path.join(PROGS, n + suf)
            if os.path.isfile(s):
                srcs.append(s)
    if not srcs:
        return {}
    proj = os.path.join(tmp, "rustproj")
    os.makedirs(proj, exist_ok=True)
    shutil.copy(os.path.join(HERE, "rust", "Cargo.lock"), proj)
    toml = open(os.path.join(HERE, "rust", "Cargo.toml")).read()
    bins = {}
    for s in srcs:
        b = os.path.basename(s)[:-3].replace(".", "_")
        bins[s] = b
        toml += '\n[[bin]]\nname = "%s"\npath = "%s"\n' % (b, s.replace("\\", "/"))
    open(os.path.join(proj, "Cargo.toml"), "w").write(toml)
    target = os.environ.get("CARGO_TARGET_DIR", os.path.join(HERE, "out", "cargo-target"))
    p = subprocess.run(["cargo", "build", "--release", "--quiet", "--target-dir", target], cwd=proj,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if p.returncode != 0:
        sys.stderr.write("  cargo build failed:\n%s\n" % p.stderr[-4000:])
    exe = {}
    for s, b in bins.items():
        e = os.path.join(target, "release", b + race.EXE)
        if p.returncode == 0 and os.path.isfile(e):
            exe[s] = e
    return exe


def build_go(src, tmp):
    out = os.path.join(tmp, "go-" + os.path.basename(src)[:-3] + race.EXE)
    p = subprocess.run(["go", "build", "-o", out, src], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       cwd=tmp, text=True, env=dict(os.environ, GO111MODULE="off"))
    if p.returncode != 0:
        sys.stderr.write("  go build failed: %s\n%s\n" % (src, p.stderr[-2000:]))
        return None
    return out


# ---------------------------------------------------------------- table

def mb(x):
    return "-" if x is None else "%.0f" % (x / 1e6) if x >= 1e7 else "%.1f" % (x / 1e6)


def best_vs(res, key):
    """The fastest (or smallest) of the C and Rust (default hasher) columns: the bar for a red row."""
    vals = [res[c][key] for c in ("c", "rust") if key in res.get(c, {}) and res[c][key]]
    return min(vals) if vals else None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("names", nargs="*")
    ap.add_argument("--runs", type=int, default=5)
    ap.add_argument("--scale", type=float, default=1.0, help="multiply every size in NAME.args and NAME.data")
    ap.add_argument("--timeout", type=int, default=300)
    ap.add_argument("--data", help="where generated inputs are kept (default tools/bench/std/out/data)")
    ap.add_argument("--no-python", action="store_true", help="skip the Python column")
    ap.add_argument("--md")
    ap.add_argument("--json")
    a = ap.parse_args()
    names = a.names or sorted(f[:-4] for f in os.listdir(PROGS) if f.endswith(".ail"))
    cache = a.data or os.path.join(HERE, "out", "data")
    os.makedirs(cache, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix="stdbench-")
    rows = []
    global RUNRSS
    try:
        RUNRSS = build_runrss(tmp)
        rust = build_rust_all(names, tmp)
        for name in names:
            ail = os.path.join(PROGS, name + ".ail")
            extra = sized(name, a.scale)
            d = data_path(name, a.scale, cache)
            if d:
                extra = extra + [d]
            res = {}
            exe = race.build_native(ail, tmp, os.environ.get("AIL_BUILD_ARGS", ""))
            if exe:
                res["ail"] = measure([exe] + extra, a.runs, a.timeout)
                res["ail1t"] = measure([exe] + extra, a.runs, a.timeout, {"AIL_THREADS": "1"})
            else:
                res["ail"] = res["ail1t"] = {"err": "build"}
            for col, suf in (("c", ".c"), ("rust", ".rs"), ("rustfx", ".fx.rs"), ("go", ".go")):
                src = os.path.join(PROGS, name + suf)
                if not os.path.isfile(src) or (col == "go" and not shutil.which("go")):
                    res[col] = {"err": "no twin"}
                    continue
                if col == "c":
                    e = build_c(src, tmp)
                elif col == "go":
                    e = build_go(src, tmp)
                else:
                    e = rust.get(src)
                res[col] = measure([e] + extra, a.runs, a.timeout) if e else {"err": "build"}
            src = os.path.join(PROGS, name + ".py")
            res["python"] = measure([sys.executable, "-I", src] + extra, a.runs, a.timeout) \
                if os.path.isfile(src) and not a.no_python else {"err": "no twin"}
            # The reference output is the first column that ran, preferring the mature twins.
            ref = next((res[c]["out"] for c in ("c", "rust", "go", "python", "ail") if "out" in res.get(c, {})), None)
            for c, r in res.items():
                if "out" in r and ref is not None and r["out"].replace(b"\r\n", b"\n") != ref.replace(b"\r\n", b"\n"):
                    sys.stderr.write("  %s %s DIFF:\n    ref %r\n    got %r\n" % (name, c, ref[:300], r["out"][:300]))
                    res[c] = {"err": "DIFF"}
            size = os.path.basename(d) if d else " ".join(extra)
            rows.append((name, size, res))
            sys.stderr.write("  %s done\n" % name)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    head = ["program", "size"] + ["%s s" % c for c in COLS] + ["ail1t/%s" % c for c in VS] \
        + ["%s MB" % c for c in COLS[1:6]] + ["mem/%s" % c for c in ("c", "rust", "go")] + ["red"]
    table = [head]
    for name, size, res in rows:
        line = [name, size]
        for c in COLS:
            r = res[c]
            line.append(race.fmt(r["med"]) if "med" in r else r.get("err", "-"))
        for c in VS:
            line.append(race.ratio(res["ail1t"].get("min"), res[c].get("min")))
        for c in COLS[1:6]:
            line.append(mb(res[c].get("rss")))
        for c in ("c", "rust", "go"):
            line.append(race.ratio(res["ail1t"].get("rss"), res[c].get("rss")))
        t, m = best_vs(res, "min"), best_vs(res, "rss")
        red = []
        if t and res["ail1t"].get("min") and res["ail1t"]["min"] / t > 1.05:
            red.append("time")
        if m and res["ail1t"].get("rss") and res["ail1t"]["rss"] / m > 1.05:
            red.append("mem")
        line.append("+".join(red) if red else "")
        table.append(line)
    widths = [max(len(r[i]) for r in table) for i in range(len(head))]
    for r in table:
        print("  ".join(v.ljust(widths[0]) if i == 0 else v.rjust(widths[i]) for i, v in enumerate(r)))

    if a.json:
        with open(a.json, "w") as f:
            json.dump({"runs": a.runs, "scale": a.scale, "columns": COLS, "rows": [
                {"program": n, "size": s, "cells": {c: {k: v for k, v in r.items() if k != "out"} for c, r in res.items()}}
                for n, s, res in rows]}, f, indent=1)
    if a.md:
        ail_rev = subprocess.run(["git", "-C", race.ROOT, "rev-parse", "--short", "HEAD"],
                                 stdout=subprocess.PIPE, text=True).stdout.strip()
        env = [("date", time.strftime("%Y-%m-%d", time.gmtime())), ("AIL commit", ail_rev),
               ("os", "%s %s" % (platform.system(), platform.machine())),
               ("cpu", "%s, %d logical cores" % (race.cpu_name(), os.cpu_count() or 0)),
               ("load at start", " ".join("%.2f" % x for x in os.getloadavg())),
               ("runs per cell", "%d (median shown; ratios use the best run; memory is the peak RSS)" % a.runs),
               ("gcc", race.tool_version(["gcc", "--version"]) or "-"),
               ("rustc", race.tool_version(["rustc", "--version"]) or "-"),
               ("go", race.tool_version(["go", "version"]) or "-"),
               ("python", platform.python_version())]
        lines = ["# Everyday-ops and std benchmarks", "",
                 "Generated by `tools/bench/std/std.py`. Seconds of wall time for the whole process; MB of peak RSS.",
                 "`ail1t/X` is the single-threaded AIL run over X's best run: below 1 means AIL is faster.",
                 "`red` marks a row where AIL is more than 5% slower (time) or larger (mem) than the best of C and Rust.", "",
                 "## Environment", ""] + ["- %s: %s" % kv for kv in env]
        lines += ["", "## Results", "", "| " + " | ".join(head) + " |",
                  "|" + "|".join(["---", "---:"] + ["---:"] * (len(head) - 2)) + "|"]
        lines += ["| " + " | ".join(r) + " |" for r in table[1:]]
        lines += [""]
        open(a.md, "w").write("\n".join(lines))


if __name__ == "__main__":
    main()
