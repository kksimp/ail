#!/usr/bin/env python3
"""Strings built, cut and kept in loops, lists, maps and structs, against a Python twin.

strings.py TREE SEED COUNT: COUNT programs, each with its own seed; a wrong one is printed with its seed."""

import os, random, subprocess, sys, tempfile

T = sys.argv[1]
B = T + "/.native/ail"
W = os.environ.get("OUT") or tempfile.mkdtemp()
os.makedirs(W, exist_ok=True)
env = dict(os.environ, AIL_ROOT=T, AIL_COMPILER=T + "/compiler", AIL_CHECK_TESTS="0", AIL_FIX="0")
LIT = [
    "",
    "a",
    "b",
    "ab",
    "ba",
    "abc",
    " ",
    "  ",
    ",",
    ", ",
    "é",
    "€",
    "😀",
    "aé",
    "x,y",
    "A",
    "zZ",
    "0",
    "12",
    "-7",
    "a\\nb",
    "\\n",
    "longer than sixteen bytes",
    "tab",
]
PH = """import sys
def rep(a,b,c): return a.replace(b,c) if b else a
def cnt(a,b): return a.count(b) if b else 0
def find(a,b):
    k=a.find(b); return None if k<0 else k
def rfind(a,b):
    k=a.rfind(b); return None if k<0 else k
def num(a):
    import re
    return int(a) if re.fullmatch(r'[+-]?[0-9]+',a) and len(a)<15 else None
def cap(s): return s[:40] if len(s)>120 else s
def q(s): return s.replace('\\n','|')
"""
AH = """fn cap(s str) str
    if s.len() > 120 then s.slice(0, 40) else s

fn q(s str) str
    s.replace("\\n", "|")

struct Doc
    name str
    parts List[str]
    n int

fn Doc.add(mut self, s str)
    self.parts.push(s)
    self.name = cap("{self.name}{s}")
    self.n += s.len()

"""


def gen(sd):
    R = random.Random(sd)
    A = []
    P = []
    S = ["s", "t", "u"]
    N = ["n", "k"]
    cn = [0]

    def lit():
        x = R.choice(LIT)
        return f'"{x}"'

    def num():
        r = R.random()
        if r < 0.3:
            x = str(R.randint(0, 5))
            return x, x
        if r < 0.6:
            x = R.choice(N)
            return x, x
        v = R.choice(S)
        if r < 0.8:
            return f"{v}.len()", f"len({v})"
        if r < 0.9:
            l = lit()
            l = l if l != '""' else '"a"'
            return f"{v}.count({l})", f"cnt({v},{l})"
        return f"{v}.byte_len()", f"len({v}.encode())"

    def st(d=0):
        r = R.random()
        v = R.choice(S)
        if r < 0.25 or d > 2:
            return v, v
        if r < 0.38:
            l = lit()
            return l, l
        if r < 0.52:
            a, p = st(d + 1)
            b, q = st(d + 1)
            n, m = num()
            k = R.randint(0, 3)
            if '"' in a or '"' in b or '"' in n:
                a = p = v
                b = q = R.choice(S)
                n = m = R.choice(N)
            return [
                (f'"{{{a}}}{{{b}}}"', f"({p}+{q})"),
                (f'"<{{{a}}}|{{{n}}}>"', f'("<"+{p}+"|"+str({m})+">")'),
                (f'"{{{n}}}:{{{a}}}"', f'(str({m})+":"+{p})'),
                (f'"{{{a}}}-{{{a}}}"', f'({p}+"-"+{p})'),
            ][k]
        if r < 0.62:
            n, m = num()
            n2, m2 = num()
            return (
                f"{v}.slice({n}.min({v}.len()), {n}.min({v}.len()).max({n2}.min({v}.len())))",
                f"{v}[min({m},len({v})):max(min({m},len({v})),min({m2},len({v})))]",
            )
        if r < 0.68:
            a = lit()
            a = a if a != '""' else '","'
            b = lit()
            return f"{v}.replace({a}, {b})", f"rep({v},{a},{b})"
        if r < 0.74:
            o = R.choice(
                [
                    ("trim", "strip"),
                    ("trim_start", "lstrip"),
                    ("trim_end", "rstrip"),
                    ("to_upper", "upper"),
                    ("to_lower", "lower"),
                ]
            )
            return f"{v}.{o[0]}()", f"{v}.{o[1]}()"
        if r < 0.78:
            k = R.randint(0, 3)
            return f"{v}.repeat({k})", f"({v}*{k})"
        if r < 0.82:
            n = R.randint(0, 12)
            c = R.choice(" .0")
            o = R.choice([("pad_left", "rjust"), ("pad_right", "ljust")])
            return f"{v}.{o[0]}({n}, '{c}')", f"{v}.{o[1]}({n},'{c}')"
        if r < 0.87:
            l = R.choice([",", " ", "a", "-"])
            j = lit()
            return f'{v}.split("{l}").join({j})', f'({j}).join({v}.split("{l}"))'
        if r < 0.90:
            return f"parts.join({(l:=lit())})", f"({l}).join(parts)"
        if r < 0.93:
            n, m = num()
            return f"(parts.get({n}) else {v})", f"(parts[{m}] if {m}<len(parts) else {v})"
        if r < 0.96:
            p = lit()
            return f"({v}.strip_prefix({p}) else {v})", f"({v}[len({p}):] if {v}.startswith({p}) else {v})"
        return f"(if {v} < t then {v} else t)", f"({v} if {v}.encode()<t.encode() else t)"

    def cond():
        v = R.choice(S)
        w = R.choice(S)
        l = lit()
        n, m = num()
        k = R.randint(0, 8)
        return [
            (f"{v} == {w}", f"{v}=={w}"),
            (f"{v} != {w}", f"{v}!={w}"),
            (f"{v}.contains({l})", f"{l} in {v}"),
            (f"{v}.starts_with({l})", f"{v}.startswith({l})"),
            (f"{v}.ends_with({l})", f"{v}.endswith({l})"),
            (f"{v}.len() > {n}", f"len({v})>{m}"),
            (f"{v} < {w}", f"{v}.encode()<{w}.encode()"),
            (f"m.contains({v})", f"{v} in m"),
            (f"parts.contains({v})", f"{v} in parts"),
        ][k]

    def stmt(d, I, J):
        r = R.random()
        v = R.choice(S)
        if r < 0.30:
            a, p = st()
            A.append(f"{I}{v} = cap({a})")
            P.append(f"{J}{v}=cap({p})")
        elif r < 0.40:
            a, p = st()
            tq = '"' in a
            cn[0] += 1
            jn = f"j{cn[0]}_"
            A.append(
                f'{I}{jn} := {a}\n{I}{v} = "{{{v}}}{{{jn}}}"'
                if tq or "{" in a
                else f'{I}{v} = "{{{v}}}{{{a}}}"'
            )
            P.append(f"{J}{v}+={p}")
            A.append(f"{I}{v} = cap({v})")
            P.append(f"{J}{v}=cap({v})")
        elif r < 0.48:
            a, p = st()
            A.append(f"{I}parts.push({a})")
            P.append(f"{J}parts.append({p})")
        elif r < 0.53:
            a, p = st()
            A.append(f"{I}if parts.len() > 0\n{I}    parts[n % parts.len()] = {a}")
            P.append(f"{J}if len(parts)>0: parts[n%len(parts)]={p}")
        elif r < 0.58:
            n, m = num()
            A.append(f"{I}n = ({n} + n) % 97")
            P.append(f"{J}n=({m}+n)%97")
        elif r < 0.64:
            a, p = st()
            A.append(f"{I}m[{a}] = (m.get({a}) else 0) + 1")
            P.append(f"{J}m[{p}]=m.get({p},0)+1")
        elif r < 0.68:
            a, p = st()
            A.append(f"{I}doc.add({a})")
            P.append(f"{J}x_={p}; doc[1].append(x_); doc[0]=cap(doc[0]+x_); doc[2]+=len(x_)")
        elif r < 0.72:
            a, p = R.choice(
                [
                    ("doc.name", "doc[0]"),
                    ('doc.parts.join("")', "''.join(doc[1])"),
                    ('"{doc.n}"', "str(doc[2])"),
                ]
            )
            A.append(f"{I}{v} = cap({a})")
            P.append(f"{J}{v}=cap({p})")
        elif r < 0.76:
            l = lit()
            l = '"a"' if l == '""' else l
            f = R.choice(["find", "rfind"])
            A.append(f"{I}if at := {v}.{f}({l})\n{I}    n = (n + at) % 97\n{I}    {v} = {v}.slice(at)")
            P.append(f"{J}at={f}({v},{l})\n{J}if at is not None:\n{J}    n=(n+at)%97\n{J}    {v}={v}[at:]")
        elif r < 0.79:
            A.append(f"{I}n += {v}.to_int() else 1\n{I}n = n.abs() % 97")
            P.append(f"{J}y_=num({v}); n+=1 if y_ is None else y_\n{J}n=abs(n)%97")
        elif r < 0.83:
            A.append(f'{I}print("{{n}} {{q(s)}} {{q(t)}}")')
            P.append(f"{J}print(n,q(s),q(t))")
        elif r < 0.89:
            a, p = cond()
            A.append(f"{I}if {a}")
            P.append(f"{J}if {p}:")
            blk(d + 1, I, J)
            if R.random() < 0.4:
                A.append(f"{I}else")
                P.append(f"{J}else:")
                blk(d + 1, I, J)
        elif d < 3:
            cn[0] += 1
            x = f"w{cn[0]}"
            k = R.randint(0, 5)
            if k == 0:
                A.append(f"{I}for {x} in 0..{R.randint(1,5)}")
                P.append(f'{J}for {x} in range({A[-1].split("..")[1]}):')
                N.append(x)
                blk(d + 1, I, J)
                N.remove(x)
            elif k == 1:
                A.append(f'{I}for c{x} in {v}.chars()\n{I}    {x} := "{{c{x}}}"')
                P.append(f"{J}for {x} in {v}:")
                S_ = list(S)
                blkr(d, I, J, x)
            elif k == 2:
                A.append(f'{I}for {x} in {v}.split("{(l:=R.choice([",","a"," "]))}")')
                P.append(f'{J}for {x} in {v}.split("{l}"):')
                blkr(d, I, J, x)
            elif k == 3:
                A.append(f"{I}for c{x} in {v}.to_bytes()\n{I}    {x} := c{x}.to_int()")
                P.append(f"{J}for {x} in {v}.encode():")
                N.append(x)
                blk(d + 1, I, J)
                N.remove(x)
            elif k == 4:
                A.append(f"{I}for {x} in parts")
                P.append(f"{J}for {x} in list(parts):")
                blkr(d, I, J, x)
            else:
                A.append(f"{I}mut {x} := 0\n{I}while {x} < {v}.len().min(6)\n{I}    {x} += 1")
                P.append(f"{J}{x}=0\n{J}while {x}<min(len({v}),6):\n{J}    {x}+=1")
                N.append(x)
                blk(d + 1, I, J)
                N.remove(x)
        else:
            A.append(f"{I}n += 1")
            P.append(f"{J}n+=1")

    def blkr(d, I, J, x):  # x is read only: put it through an assignment first
        v = R.choice(S)
        o = R.choice(["{x}", "{v}{x}", "{x}{v}".replace("v", "v")])
        A.append(f'{I}    {v} = cap("{{{x}}}{{{v}}}")' if R.random() < 0.5 else f"{I}    {v} = {x}")
        P.append(f"{J}    {v}=" + (f"cap({x}+{v})" if "cap" in A[-1] else x))
        blk(d + 1, I, J)

    def blk(d, I, J):
        A.append(f"{I}    n += 0")
        P.append(f"{J}    fuel[0]-=1\n{J}    if fuel[0]<0: sys.exit(9)")
        for _ in range(R.randint(1, 3)):
            stmt(d, I + "    ", J + "    ")

    for _ in range(R.randint(8, 16)):
        stmt(0, "    ", "")
    A.append(
        '    print("{n} {k} {q(s)}|{q(t)}|{q(u)}")\n    print(q(parts.join("/")))\n    for key in m.keys().sorted()\n        print("{q(key)} {m[key]}")\n    print("{q(doc.name)} {doc.n} {q(doc.parts.join("+"))}")'
    )
    P.append(
        "print(f'{n} {k} {q(s)}|{q(t)}|{q(u)}')\nprint(q('/'.join(parts)))\nfor key in sorted(m,key=lambda z:z.encode()): print(q(key),m[key])\nprint(f'{q(doc[0])} {doc[2]} {q(\"+\".join(doc[1]))}')"
    )
    return (
        AH
        + 'fn main()\n    mut s := "ab,c"\n    mut t := "é x"\n    mut u := ""\n    mut n := 3\n    k := 2\n    mut parts := ["p", "a,b"]\n    mut m := Map[str, int]()\n    mut doc := Doc(name: "d", parts: [], n: 0)\n    u = "{k}"\n'
        + "\n".join(A)
        + "\n",
        PH
        + "fuel=[1500]\ns='ab,c';t='é x';u='2';n=3;k=2;parts=['p','a,b'];m={};doc=['d',[],0]\n"
        + "\n".join(P)
        + "\n",
    )


tot = {}
for sd in range(int(sys.argv[2]), int(sys.argv[2]) + int(sys.argv[3])):
    a, p = gen(sd)
    f = f"{W}/{sd}.ail"
    open(f, "w").write(a)
    open(f"{W}/{sd}.py", "w").write(p)
    w = subprocess.run(["python3", "-I", f"{W}/{sd}.py"], capture_output=True, text=True)
    if w.returncode:
        k = "long" if w.returncode == 9 else "PY"
        tot[k] = tot.get(k, 0) + 1
        if k == "PY":
            print(sd, "PY", w.stderr[-200:])
        continue
    r = subprocess.run([B, "check", "--no-fix", f], capture_output=True, text=True, env=env)
    e = [l for l in (r.stdout + r.stderr).split("\n") if "error[" in l]
    if e:
        k = "check"
        print(sd, "CHECK", e[0][:260])
    else:
        r = subprocess.run([B, "run", f], capture_output=True, text=True, env=env)
        k = "ok"
        if r.returncode or r.stdout != w.stdout:
            k = "BAD"
            o = r.stdout.split("\n")
            q = w.stdout.split("\n")
            j = next((j for j, (x, y) in enumerate(zip(o, q)) if x != y), min(len(o), len(q)))
            print(
                sd,
                "BAD line",
                j,
                "got",
                o[j : j + 1],
                "want",
                q[j : j + 1],
                r.stderr[:250].replace("\n", " | "),
                flush=True,
            )
    tot[k] = tot.get(k, 0) + 1
print(tot)
sys.exit(1 if tot.get("BAD") or tot.get("check") or tot.get("PY") else 0)
