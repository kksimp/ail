#!/usr/bin/env python3
"""One answer for one module (mod.unit.7): `ail check` finds the same mistakes in a file whether it is the program or a
module that a program imports.

  python3 tools/fuzz/module/run.py [NAME-PATTERN] [--ail CMD] [--every N] [--shard K/N] [--seconds N] [--keep DIR]

The programs are the mistakes tests, the complete examples of the spec, the test cases and the modules of std. Each is
checked three times: as the root module, as a module that the program imports and does not call, and as one whose `main`
the program calls. The errors and warnings must be the same, by rule and position. ALLOWED lists what may differ, with
the reason. Programs with no mistake are taken one in N (--every), since they find less. `--shard K/N` takes every N-th
of the programs from the K-th on (from 0), so N runs together take each once. The last line is
`SAMECHECK GREEN` or `SAMECHECK RED (n programs)`; the status is 0 only for green.
"""

import argparse
import concurrent.futures
import fnmatch
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

# A rule that may answer differently, and why.
ALLOWED = {
    "mod.main.1": "only the root module needs a `main`",
    "expr.bind.14": "only the program's own main file gets unused-name warnings (expr.bind.14)",
    "expr.bind.15": "only the program's own main file gets unused-name warnings (expr.bind.14)",
}
# A rule that says nothing yet in a module about these words (ADR 1868, second step).
LATER = {
    "mod.unit.1": re.compile(r"is a prelude (type|trait);|is already a built-in trait"),
    "expr.bind.5": re.compile(r"is already (a|an|the) (prelude |built-in )?(type|trait)"),
    "trait.method.7": re.compile(""),
}
# One program and rule each: the difference is right there.
ALLOWED_IN = {
    ("cases/error_decl_errors", "expr.block.2"): "`main` is an ordinary function in a module, so it is checked as one",
    ("spec/05-expressions", "expr.name.1"): "a second report about a name whose first mistake both checks report",
}
LINE = re.compile(r"(?:\./)?(\S.*?\.ail):(\d+):(\d+): (error|warning)\[([\w.]+)\]: (.*)")
MAIN = re.compile(r"^fn main\(\)[ \t]*$", re.M)


def programs(root):
    """(name, {file: text}, whether it is known to hold a mistake)"""
    for f in under(root, "tests/mistakes/*.ail"):
        yield "mistakes/" + os.path.basename(f)[:-4], {"p.ail": read(root, f)}, True
    for f in under(root, "tests/cases/*.ail"):
        bad = os.path.exists(os.path.join(root, f[:-4] + ".rules"))
        yield "cases/" + os.path.basename(f)[:-4], {"p.ail": read(root, f)}, bad
    for f in under(root, "docs/spec/*.md"):
        text = read(root, f)
        for m in re.finditer(r"^```ail([^\n]*)\n(.*?)^```", text, re.M | re.S):
            if m[2].strip() and "pkg=" not in m[1] and "fragment" not in m[1]:
                line = text.count("\n", 0, m.start()) + 1
                yield f"spec/{os.path.basename(f)[:-3]}:{line}", {"p.ail": m[2]}, "error=" in m[1]
    for d in sorted({os.path.dirname(f) for f in under(root, "std/**/*.ail")} - {"std"}):
        files = {os.path.basename(f): read(root, f) for f in under(root, d + "/*.ail")}
        yield d, files, True


def under(root, pattern):
    """The files under `root` that match, relative to it (`root_dir` of `glob` needs Python 3.10; macOS has 3.9)."""
    return sorted(os.path.relpath(f, root) for f in glob.glob(os.path.join(glob.escape(root), pattern), recursive=True))


def read(root, path):
    with open(os.path.join(root, path), encoding="utf-8") as f:
        return f.read()


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def check(ail, folder, files):
    """The mistakes that `ail check FOLDER` reports in `files`, as {(file, line, col, kind, rule): words}."""
    try:
        r = subprocess.run([*ail, "check", "--no-fix", folder], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=120)
    except subprocess.TimeoutExpired:
        return {("", 0, 0, "error", "timeout"): "did not end in 120 s"}
    text = r.stdout.decode("utf-8", "replace")
    out = {}
    for m in map(LINE.match, text.splitlines()):
        if m and os.path.basename(m[1]) in files:
            out[(os.path.basename(m[1]), int(m[2]), int(m[3]), m[4], m[5])] = m[6]
    if r.returncode not in (0, 1, 2):
        out[("", 0, 0, "error", "crash")] = f"status {r.returncode}: {text[-300:]}"
    return out


def compare(ail, work, name, files):
    """The differences, as (how it was reached, "missed" or "extra", mistake, words)."""
    base = os.path.join(work, re.sub(r"\W", "_", name))
    for f, text in files.items():
        write(os.path.join(base, "alone", f), text)
        write(os.path.join(base, "imported", "prog", f), text)
    write(os.path.join(base, "imported", "root_main.ail"), "use prog\n\nfn main()\n    print(1)\n")
    alone = check(ail, os.path.join(base, "alone"), files)
    ways = [("imported", check(ail, os.path.join(base, "imported"), files))]
    # A second function that calls `main`, after the last line, so that no position moves.
    text = next(iter(files.values()))
    clean_text = not any(k[4].startswith(("gram.", "lex.")) for k in alone)
    if len(files) == 1 and MAIN.search(text) and "samecheck_go" not in text and clean_text:
        write(os.path.join(base, "called", "prog", next(iter(files))),
              text.rstrip("\n") + "\n\npub fn samecheck_go()\n    main()\n")
        write(os.path.join(base, "called", "root_main.ail"), "use prog\n\nfn main()\n    prog.samecheck_go()\n")
        ways.append(("called", check(ail, os.path.join(base, "called"), files)))
    found = []
    for way, got in ways:
        for k in sorted(alone.keys() ^ got.keys()):
            if k[4] in ALLOWED or (name.split(":")[0], k[4]) in ALLOWED_IN:
                continue
            if k in alone and k[4] in LATER and LATER[k[4]].search(alone[k]):
                continue
            found.append((way, "missed" if k in alone else "extra", k, alone.get(k) or got.get(k)))
    if not found:
        shutil.rmtree(base, ignore_errors=True)
    return found, len(alone)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("pattern", nargs="?", default="*", help="only the programs whose name matches, such as 'spec/*'")
    # On Windows `ail` without `.exe` is the shell script; Git's `sh` runs it, as the other suites do.
    p.add_argument("--ail", default="sh ./ail" if os.name == "nt" else "./ail", help="the compiler to test")
    p.add_argument("--every", type=int, default=1, help="take one in N of the programs with no known mistake")
    p.add_argument("--shard", default="0/1", help="K/N: part K, from 0, of N parts")
    p.add_argument("--seconds", type=int, default=900, help="stop, and fail, after this long")
    p.add_argument("--keep", default="", help="keep the programs that differ here")
    p.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    a = p.parse_args()
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")
    todo, clean = [], 0
    for name, files, bad in programs(root):
        if not fnmatch.fnmatch(name, a.pattern):
            continue
        if not bad:
            clean += 1
            if clean % a.every:
                continue
        todo.append((name, files))
    part, parts = map(int, a.shard.split("/"))
    if not 0 <= part < parts:
        p.error("--shard K/N needs 0 <= K < N")
    total, todo = len(todo), todo[part::parts]
    end = time.monotonic() + a.seconds
    work = a.keep or tempfile.mkdtemp(prefix="ail-samecheck-")
    red = with_mistakes = 0
    # A check that runs `@test` or derive code first brings the tree's own compiler up to date: once, not once a job.
    subprocess.run([*a.ail.split(), "check", "--no-fix", os.path.join(root, "tests/cases/names_apart.ail")],
                   stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        def one(item):
            if time.monotonic() > end:
                return None
            return compare(a.ail.split(), work, *item)
        for (name, _), result in zip(todo, pool.map(one, todo)):
            if result is None:
                red += 1
                print(f"FAIL not done after {a.seconds} s: stopped before {name}")
                break
            found, count = result
            with_mistakes += count > 0
            if not found:
                continue
            red += 1
            print(f"FAIL mod.unit.7 {name}")
            for way, what, k, words in found[:6]:
                print(f"  {way}: {what} {k[0]}:{k[1]}:{k[2]} {k[3]}[{k[4]}] {words[:160]}")
    if not a.keep:
        shutil.rmtree(work, ignore_errors=True)
    if parts > 1:
        print(f"SHARD samecheck {part}/{parts} total {total} ran {len(todo)}")
    print(f"samecheck: {len(todo)} programs, {with_mistakes} with a mistake")
    print("SAMECHECK GREEN" if red == 0 else f"SAMECHECK RED ({red} programs)")
    sys.exit(1 if red else 0)


if __name__ == "__main__":
    main()
