#!/usr/bin/env python3
"""The row-reuse fuzz (native.reuse.4): random programs that rebuild a list of lists in a loop while other
names, lists, structs and calls hold on to parts of it, each built with the pass and without it.

  python3 tools/fuzz/rowreuse/run.py [COUNT [SEED [OUTDIR]]] [--ail BINARY] [--seconds N]

BINARY is a compiler (`ail`); AIL_ROOT names its tree. Every program prints a checksum of each value it can
still read after every turn, so a row refilled while something held it shows as a difference. The last line
says how many programs took the pass; a run where few do tests little.
"""

import argparse
import os
import random
import subprocess
import sys
import tempfile
import time

HELPERS = """
struct Holder
    g List[List[{T}]]

fn total(g List[List[{T}]]) {T}
    mut s := {zero}
    for r in 0..g.len()
        for c in 0..g[r].len()
            s = s * {seven} + g[r][c]
            s = {wrap}
    s

fn row_total(r List[{T}]) {T}
    mut s := {zero}
    for v in r
        s = s * {seven} + v
        s = {wrap}
    s

fn all_rows(bag List[List[{T}]]) {T}
    total(bag)

fn first_of(g List[List[{T}]]) List[{T}]
    g[0]

fn keep_in(mut bag List[List[{T}]], g List[List[{T}]])
    bag.push(g[g.len() - 1])

fn bump(mut g List[List[{T}]])
    g[0][0] = g[0][0] + {one}
    g[g.len() - 1].push({one})

fn hold(g List[List[{T}]]) Holder
    Holder(g: g)

fn twice(g List[List[{T}]]) List[List[{T}]]
    n := g.len()
    m := g[0].len()
    [[g[i][j] + g[i][j] for j in 0..m] par for i in 0..n]

fn run(n int, m int, turns int) List[List[{T}]]
    mut x := [[{cell0} for j in 0..m] for i in 0..n]
"""


def comp(r, kind):
    """A comprehension that reads `x` and gives the next one."""
    plus = "{one}"
    body = r.choice(
        [
            "x[i][j] + {one}",
            "x[n - 1 - i][j] + {one}",
            "x[i][m - 1 - j]",
            "x[(i + 1) % n][j] + x[i][(j + 1) % m]",
            "x[i][j] + x[0][0] + x[n - 1][m - 1]",
            "{cell0} + {turn}",
        ]
    )
    inner = f"[{body} for j in 0..m]"
    if kind == "plain":
        return f"[{inner} for i in 0..n]"
    if kind == "par":
        return f"[{inner} par for i in 0..n]"
    if kind == "filter":
        return f"[{inner} for i in 0..n if i % 7 != 3 or i < 2]"
    if kind == "other":
        return f"[[x[i][j] + {plus} for j in 0..m + s % 3] for i in 0..n]"
    return f"[{inner} for i in 0..n]"


# One statement of the loop body, and what it needs declared before the loop.
MOVES = {
    "keep_row": ("mut kr := [{zero}]", "if s == 1\n    kr = x[1]", "row_total(kr)"),
    "keep_last_row": ("mut kl := [{zero}]", "kl = x[n - 1]", "row_total(kl)"),
    "keep_row_late": ("mut kb := [{zero}]", "print(row_total(kb))\nkb = x[s % n]", "row_total(kb)"),
    "keep_whole": ("mut kw := [[{zero}]]", "if s % 3 == 1\n    kw = x", "total(kw)"),
    "keep_prev": ("mut kp := [[{zero}]]", "print(total(kp))\nkp = x", "total(kp)"),
    "push_row": ("mut bag := List[List[{T}]]()", "bag.push(x[s % n])", "all_rows(bag)"),
    "call_keeps": ("mut bag2 := List[List[{T}]]()", "keep_in(mut bag2, x)", "all_rows(bag2)"),
    "call_returns": ("mut fr := [{zero}]", "if s == 2\n    fr = first_of(x)", "row_total(fr)"),
    "call_holds": ("mut h := Holder(g: [[{zero}]])", "if s == 1\n    h = hold(x)", "total(h.g)"),
    "field": ("mut f := Holder(g: [[{zero}]])", "if s % 2 == 1\n    f.g = x", "total(f.g)"),
    "into_other": ("mut o := [[{zero}] for i in 0..n]", "o[s % n] = x[(s + 1) % n]", "total(o)"),
    "bump": ("", "bump(mut x)", None),
    "write": ("", "x[s % n][0] = x[s % n][0] + {one}", None),
    "grow_row": ("", "x[s % n].push({one})", None),
    "swap_rows": ("", "t := x[0]\nx[0] = x[n - 1]\nx[n - 1] = t", None),
    "same_row": ("", "x[0] = x[1]\nx[0][0] = x[0][0] + {one}", None),
    "read_par": ("mut rp := [[{zero}]]", "rp = twice(x)", "total(rp)"),
    "task": ("mut got := {zero}", "t := spawn total(x)\ngot = got + (t.wait() else {zero})\ngot = {wrapgot}", "got"),
    "task_row": ("mut got2 := {zero}", "t2 := spawn row_total(x[0])\ngot2 = got2 + (t2.wait() else {zero})\ngot2 = {wrapgot2}", "got2"),
    "closure_now": ("", "print([0, 1].map(|k| x[k][0]))", None),
    "closure_kept": ("mut cl := List[fn() {T}]()", "if s == 1\n    cl.push(|| x[1][0])", None),
    "closure_show": ("mut cl2 := List[fn() {T}]()", "cl2.push(|| x[s % n][0])\nprint([f() for f in cl2])", None),
}


def program(seed):
    r = random.Random(seed)
    T = r.choice(["int", "int", "float"])
    fill = {
        "T": T,
        "zero": "0" if T == "int" else "0.0",
        "one": "1" if T == "int" else "1.0",
        "seven": "7" if T == "int" else "0.5",
        "cell0": "i * 31 + j" if T == "int" else "(i * 31 + j).to_float()",
        "turn": "s" if T == "int" else "s.to_float()",
        "wrap": "s % 1000003" if T == "int" else "s",
        "wrapgot": "got % 1000003" if T == "int" else "got",
        "wrapgot2": "got2 % 1000003" if T == "int" else "got2",
    }

    def f(text):
        return text.replace("{turn}", fill["turn"]).format(**fill)

    n = r.choice([3, 5, 17, 64, 200])
    m = r.choice([2, 9, 40, 300])
    turns = r.choice([4, 6, 9])
    kinds = ["plain", "plain", "par", "par", "filter", "other"]
    count = r.choice([0, 1, 1, 1, 2, 3])
    names = r.sample(list(MOVES), count)
    out = [HELPERS]
    for k in names:
        if MOVES[k][0]:
            out.append("    " + MOVES[k][0] + "\n")
    out.append("    for s in 0..turns\n")
    body = []
    assign = "x = " + comp(r, r.choice(kinds))
    shape = r.choice(["once"] * 6 + ["sometimes", "continue", "twice", "nested"])
    if shape == "sometimes":
        assign = "if s % 3 != 1\n    " + assign
    elif shape == "continue":
        assign = "if s % 4 == 2\n    continue\n" + assign
    elif shape == "twice":
        assign = assign + "\nx = " + comp(r, r.choice(kinds))
    elif shape == "nested":
        assign = "for u in 0..3\n    " + assign
    moves = [MOVES[k][1] for k in names]
    at = r.randrange(len(moves) + 1)
    body = moves[:at] + [assign] + moves[at:]
    body.append("print(total(x))")
    for k in names:
        if MOVES[k][2]:
            body.append(f"print({MOVES[k][2]})")
    for stmt in body:
        for line in stmt.split("\n"):
            out.append("        " + line + "\n")
    for k in names:
        if MOVES[k][2]:
            out.append(f"    print({MOVES[k][2]})\n")
    out.append("    x\n\n")
    out.append("fn main()\n")
    out.append(f"    a := run({n}, {m}, {turns})\n")
    out.append("    print(total(a))\n")
    out.append(f"    b := run({n}, {m}, {turns + 1})\n")
    out.append("    print(total(a))\n    print(total(b))\n")
    text = f("".join(out))
    return text


def sh(cmd, env=None):
    return subprocess.run(cmd, capture_output=True, text=True, env=env, timeout=120)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("count", nargs="?", type=int, default=200)
    p.add_argument("seed", nargs="?", type=int, default=1)
    p.add_argument("outdir", nargs="?")
    p.add_argument("--ail", required=True)
    p.add_argument("--seconds", type=int, default=3600)
    a = p.parse_args()
    out = a.outdir or tempfile.mkdtemp(prefix="rowreuse-")
    os.makedirs(out, exist_ok=True)
    root = os.environ["AIL_ROOT"]
    on = dict(os.environ, AIL_THREADS="4")
    off = dict(on, AIL_OPT_OFF="rowreuse")
    failures = took = ran = refused = 0
    start = time.time()
    for k in range(a.count):
        if time.time() - start > a.seconds:
            break
        seed = a.seed + k
        src = os.path.join(out, f"p{seed}.ail")
        with open(src, "w") as fh:
            fh.write(program(seed))
        exe, ref = src + ".on", src + ".off"
        b1 = sh([a.ail, "build", src, "-o", exe], on)
        b0 = sh([a.ail, "build", src, "-o", ref], off)
        if b0.returncode:
            refused += 1
            if refused <= 3:
                print(f"seed {seed}: does not build with the pass off:\n{(b0.stdout + b0.stderr)[:600]}")
            continue
        ran += 1
        mir = sh([a.ail, "mir", src, os.path.join(root, "compiler/rt/native")], on).stdout
        if "call rt.row_take" in mir.split("\nfn rt.")[0]:
            took += 1
        r0 = sh([ref], off)
        r1 = sh([exe], on) if not b1.returncode else None
        if r1 is None or (r0.stdout, r0.returncode) != (r1.stdout, r1.returncode):
            failures += 1
            why = "did not build" if r1 is None else f"status {r0.returncode}/{r1.returncode}"
            print(f"FAIL seed {seed}: {why}: {src}")
            continue
        for f in (src, exe, ref):
            os.remove(f)
    word = "GREEN" if not failures and ran else "RED"
    print(f"{ran} ran, {took} took the pass, {refused} refused by both, {failures} differ")
    print(f"ROWFUZZ {word} ({failures} failures)")
    return 0 if word == "GREEN" else 1


if __name__ == "__main__":
    sys.exit(main())
