#!/usr/bin/env python3
"""Random index loops: every read, write and slice near the ends of lists, against a model in Python. A trap is
a result too: each call runs in a task of its own.

bounds.py TREE SEED COUNT: COUNT programs, each with its own seed; a wrong one is printed with its seed."""

import tempfile, sys, random, subprocess, os, re

T = sys.argv[1]
B = T + "/.native/ail"
S0, N = int(sys.argv[2]), int(sys.argv[3])
NF = int(os.environ.get("NF", "12"))
env = dict(os.environ, AIL_ROOT=T, AIL_COMPILER=T + "/compiler", AIL_CHECK_TESTS="0", AIL_FIX="0")
W = os.environ.get("OUT") or tempfile.mkdtemp()


class Trap(Exception):
    pass


class Long(Exception):
    pass


class Ret(Exception):
    pass


class Brk(Exception):
    pass


class Cnt(Exception):
    pass


TY = ["int", "int", "u8", "i32", "f32", "float", "u16", "i16", "u32", "i8"]


def gen(R):
    f = {"t": R.choice(TY), "hold": R.random() < 0.2, "req": [], "c": 0}
    vs = ["n", "k"]  # readable ints
    lists = ["xs", "ys", "zs"]

    def ix(d=0):
        v = R.choice(vs)
        w = R.choice(vs)
        c = R.randint(0, 3)
        return R.choice(
            [("v", v)] * 6
            + [
                ("+", ("v", v), ("c", c)),
                ("-", ("v", v), ("c", c)),
                ("+", ("v", v), ("v", w)),
                ("-", ("v", w), ("v", v)),
                ("-", ("-", ("v", "n"), ("c", 1)), ("v", v)),
                ("-", ("-", ("len", R.choice(lists)), ("c", R.randint(0, 2))), ("v", v)),
                ("*", ("v", v), ("c", 2)),
                ("+", ("*", ("v", v), ("c", 2)), ("c", R.randint(0, 1))),
                ("+", ("*", ("v", v), ("v", "k")), ("v", w)),
                ("/", ("v", v), ("c", R.choice([2, 2, 3]))),
                ("%", ("v", v), ("c", R.choice([2, 3, 4]))),
                ("len-1", R.choice(lists)),
                ("c", c),
                ("min", ("v", v), ("-", ("len", R.choice(lists)), ("c", 1))),
                ("max", ("-", ("v", v), ("c", c)), ("c", 0)),
            ]
        )

    def bound():
        v = R.choice(vs)
        return R.choice(
            [("v", "n")] * 4
            + [("len", R.choice(lists))] * 5
            + [
                ("-", ("len", R.choice(lists)), ("c", R.randint(1, 3))),
                ("-", ("v", "n"), ("c", 1)),
                ("+", ("v", "n"), ("c", 1)),
                ("/", ("len", R.choice(lists)), ("c", 2)),
                ("v", v),
                ("min", ("len", "xs"), ("len", "zs")),
                ("min", ("v", "n"), ("len", R.choice(lists))),
            ]
        )

    def cond():
        a = ix()
        return R.choice(
            [("<", a, ("len", R.choice(lists)))] * 4
            + [
                ("<=", a, bound()),
                (">=", a, ("c", R.randint(0, 1))),
                (">", a, ("c", 0)),
                ("<", a, bound()),
                ("and", (">=", a, ("c", 0)), ("<", a, ("len", R.choice(lists)))),
                ("!=", a, bound()),
                ("or", ("<", a, ("c", 1)), ("<", a, bound())),
            ]
        )

    def val():
        r = R.random()
        if r < 0.75:
            return ("at", R.choice(lists), ix())
        return ("at", R.choice(lists), ix()) if r < 0.85 else ("v", R.choice(vs))

    def body(d, loop, mutv):
        out = []
        base = len(vs)
        for _ in range(R.randint(1, 3)):
            r = R.random()
            if r < 0.30:
                out.append(("acc", val()))
            elif r < 0.42:
                out.append(("set", ix(), val()))
            elif r < 0.50:
                out.append(("addset", ix()))
            elif r < 0.60:
                out.append(
                    (
                        "if",
                        cond(),
                        body(d + 1, loop, mutv),
                        body(d + 1, loop, mutv) if R.random() < 0.3 else None,
                    )
                )
            elif r < 0.68:
                f["c"] += 1
                n = f'a{f["c"]}'
                out.append(("let", n, ix()))
                vs.append(n)
            elif r < 0.74:
                out.append(("slice", R.choice(lists), ix(), ix(), R.random() < 0.3))
            elif r < 0.79:
                out.append(R.choice([("push",), ("pop",), ("pop",), ("trunc", ix())]))
            elif r < 0.82 and loop:
                (
                    out.append(("if", cond(), [(R.choice(["brk", "cnt"]),)], None))
                    if loop != "w"
                    else out.append(("if", cond(), [("brk",)], None))
                )
            elif r < 0.84:
                out.append(("if", cond(), [("ret",)], None))
            elif r < 0.87:
                out.append(("kchg", R.choice([1, -1])))
            elif d < 3:
                out.append(loopst(d))
            else:
                out.append(("acc", val()))
        del vs[base:]
        return out

    def loopst(d):
        f["c"] += 1
        i = f'i{f["c"]}_'
        r = R.random()
        base = len(vs)
        if r < 0.5:
            lo = R.choice(
                [("c", 0)] * 5 + [("c", 1), ("v", "k"), ("v", R.choice(vs)), ("-", ("v", "n"), ("c", 2))]
            )
            hi = bound()
            st = R.choice([1] * 6 + [2])
            rev = R.random() < 0.15 and st == 1
            vs.append(i)
            b = body(d + 1, "f", None)
            del vs[base:]
            return ("for", i, lo, hi, st, b, rev)
        if r < 0.6:
            l = R.choice(lists[:2])
            vs.append(i)
            b = body(d + 1, "f", None)
            del vs[base:]
            return ("enum", i, l, b)
        up = R.random() < 0.6
        st = R.choice([1, 1, 1, 2, 4])
        c = R.choice([None, None, cond()])
        vs.append(i)
        if up:
            lo = R.choice([("c", 0)] * 4 + [("c", 1), ("v", "k")])
            hi = bound()
            off = R.choice([0, 0, 0, st - 1, 1])
            b = body(d + 1, "w", None)
            first = R.random() < 0.3
        else:
            del vs[base:]  # the counter isn't declared yet
            lo = R.choice([("-", bound(), ("c", 1)), ("-", bound(), ("c", 1)), bound()])
            vs.append(i)
            hi = None
            off = 0
            b = body(d + 1, "w", None)
            first = R.random() < 0.3
        del vs[base:]
        return ("wh", i, lo, hi, off, st, up, b, first, c)

    b = []
    for _ in range(R.randint(1, 2)):
        b.append(loopst(0))
    if R.random() < 0.3:
        f["req"] = R.sample(
            [
                ("<=", ("v", "n"), ("len", "xs")),
                ("==", ("v", "n"), ("len", "zs")),
                ("<=", ("v", "n"), ("len", "zs")),
                (">=", ("v", "k"), ("c", 0)),
                (">=", ("v", "n"), ("c", 1)),
                ("==", ("len", "xs"), ("len", "ys")),
            ],
            R.randint(1, 2),
        )
    f["b"] = b
    return f


def L(f, l):
    return ("h." + l) if f["hold"] else l


def ex(f, e, p=0):
    o = e[0]
    if o == "v":
        return e[1]
    if o == "c":
        return str(e[1])
    if o == "len":
        return L(f, e[1]) + ".len()"
    if o == "len-1":
        return f"{L(f,e[1])}.len() - 1" if not p else f"({L(f,e[1])}.len() - 1)"
    if o in ("min", "max"):
        a = ex(f, e[1], 1)
        return f"({a}).{o}({ex(f,e[2])})"
    if o == "at":
        s = f"{L(f,e[1])}[{ex(f,e[2])}]"
        return s if f["t"] == "int" else s + ".to_int()"
    if o in ("and", "or"):
        return f"{ex(f,e[1])} {o} {ex(f,e[2])}"
    s = f"{ex(f,e[1],1)} {o} {ex(f,e[2],1)}"
    return f"({s})" if p else s


def conv(f, s):
    t = f["t"]
    return (
        s
        if t == "int"
        else (
            f"({s}).to_float()"
            if t == "float"
            else f"({s}).to_float().to_f32()" if t == "f32" else f"({s}).to_{t}()"
        )
    )


def src(f, b, d):
    o = []
    I = "    " * d
    for s in b:
        k = s[0]
        if k == "acc":
            o.append(f"{I}acc = (acc * 3 + {ex(f,s[1],1)}) % 1000003")
        elif k == "set":
            o.append(f'{I}{L(f,"zs")}[{ex(f,s[1])}] = {conv(f,"("+ex(f,s[2],1)+" % 100).abs()")}')
        elif k == "addset":
            o.append(f'{I}{L(f,"zs")}[{ex(f,s[1])}] += 1' + (".0" if f["t"] in ("f32", "float") else ""))
        elif k == "if":
            o.append(f"{I}if {ex(f,s[1])}")
            o += src(f, s[2], d + 1)
            if s[3]:
                o.append(I + "else")
                o += src(f, s[3], d + 1)
        elif k == "let":
            o.append(f"{I}{s[1]} := {ex(f,s[2])}")
        elif k == "slice":
            o.append(
                f'{I}for q in {L(f,s[1])}[{ex(f,s[2],1)}..{ex(f,s[3],1)}]\n{I}    acc = (acc * 3 + q{"" if f["t"]=="int" else ".to_int()"}) % 1000003'
            )
        elif k == "push":
            o.append(f'{I}{L(f,"zs")}.push({conv(f,"7")})')
        elif k == "pop":
            o.append(f'{I}if {L(f,"zs")}.len() > 0\n{I}    {L(f,"zs")}.remove_at({L(f,"zs")}.len() - 1)')
        elif k == "trunc":
            o.append(f'{I}{L(f,"zs")}.remove_at({ex(f,s[1])})')
        elif k == "brk":
            o.append(I + "break")
        elif k == "cnt":
            o.append(I + "continue")
        elif k == "ret":
            o.append(I + "return acc")
        elif k == "kchg":
            o.append(f"{I}k += {s[1]}" if s[1] > 0 else f"{I}k -= 1")
        elif k == "for":
            r = f"{ex(f,s[2],1)}..{ex(f,s[3],1)}"
            r = f"[z for z in {r}].reversed()" if s[6] else r.replace("..", "..=") if s[4] > 1 else r
            o.append(f"{I}for {s[1]} in {r}")
            o += src(f, s[5], d + 1)
        elif k == "enum":
            o.append(f"{I}for {s[1]}, e{s[1]} in {L(f,s[2])}.enumerate()")
            o.append(f'{I}    acc = (acc + e{s[1]}{"" if f["t"]=="int" else ".to_int()"}) % 1000003')
            o += src(f, s[3], d + 1)
        elif k == "wh":
            _, i, lo, hi, off, st, up, b2, first, c = s
            o.append(f"{I}mut {i} := {ex(f,lo)}")
            t = f"{i} + {off} < {ex(f,hi,1)}" if up and off else f"{i} < {ex(f,hi,1)}" if up else f"{i} >= 0"
            if c:
                t += " and (" + ex(f, c) + ")"
            o.append(f"{I}while {t}")
            st = f'{I}    {i} {"+" if up else "-"}= {st}'
            if first:
                o.append(st)
            o += src(f, b2, d + 1)
            if not first:
                o.append(st)
    return o


lim = {
    "u8": (0, 255),
    "i8": (-128, 127),
    "u16": (0, 65535),
    "i16": (-32768, 32767),
    "i32": (-(2**31), 2**31 - 1),
    "u32": (0, 2**32 - 1),
}


def run(f, xs, ys, zs, n, k):
    E = {"n": n, "k": k, "xs": xs, "ys": ys, "zs": zs, "acc": 1}
    st = [0]

    def ev(e):
        o = e[0]
        if o == "v":
            return E[e[1]]
        if o == "c":
            return e[1]
        if o == "len":
            return len(E[e[1]])
        if o == "len-1":
            return len(E[e[1]]) - 1
        if o == "at":
            i = ev(e[2])
            l = E[e[1]]
            if i < 0 or i >= len(l):
                raise Trap
            return l[i]
        if o == "and":
            return ev(e[1]) and ev(e[2])
        if o == "or":
            return ev(e[1]) or ev(e[2])
        a = ev(e[1])
        b = ev(e[2])
        if o in "+-*":
            return a + b if o == "+" else a - b if o == "-" else a * b
        if o == "/":
            return int(a / b)
        if o == "%":
            return a - b * int(a / b)
        if o == "min":
            return min(a, b)
        if o == "max":
            return max(a, b)
        return {"<": a < b, "<=": a <= b, ">": a > b, ">=": a >= b, "!=": a != b, "==": a == b}[o]

    def go(b):
        for s in b:
            st[0] += 1
            if st[0] > 4000:
                raise Long
            k = s[0]
            if k == "acc":
                v = E["acc"] * 3 + ev(s[1])
                E["acc"] = v - 1000003 * int(v / 1000003)
            elif k == "set":
                # the place's index is found after the value or before: only whether it traps matters, both orders trap
                v = ev(s[2])
                v = abs(v - 100 * int(v / 100))
                i = ev(s[1])
                l = E["zs"]
                if i < 0 or i >= len(l):
                    raise Trap
                if f["t"] in lim:
                    lo, hi = lim[f["t"]]
                    v = (v - lo) % (hi - lo + 1) + lo
                l[i] = v
            elif k == "addset":
                i = ev(s[1])
                l = E["zs"]
                if i < 0 or i >= len(l):
                    raise Trap
                v = l[i] + 1
                if f["t"] in lim and v > lim[f["t"]][1]:
                    raise Trap
                l[i] = v
            elif k == "if":
                if ev(s[1]):
                    go(s[2])
                elif s[3]:
                    go(s[3])
            elif k == "let":
                E[s[1]] = ev(s[2])
            elif k == "slice":
                a = ev(s[2])
                b2 = ev(s[3])
                l = E[s[1]]
                if a < 0 or b2 > len(l) or a > b2:
                    raise Trap
                for q in l[a:b2]:
                    v = E["acc"] * 3 + q
                    E["acc"] = v - 1000003 * int(v / 1000003)
            elif k == "push":
                E["zs"].append(7)
            elif k == "pop":
                if E["zs"]:
                    E["zs"].pop()
            elif k == "trunc":
                q = ev(s[1])
                if q < 0 or q >= len(E["zs"]):
                    raise Trap
                del E["zs"][q]
            elif k == "brk":
                raise Brk
            elif k == "cnt":
                raise Cnt
            elif k == "ret":
                raise Ret
            elif k == "kchg":
                E["k"] += s[1]
            elif k == "for":
                r = range(ev(s[2]), ev(s[3]) + (s[4] > 1))
                r = list(r)[::-1] if s[6] else r
                for i in r:
                    E[s[1]] = i
                    try:
                        go(s[5])
                    except Brk:
                        break
                    except Cnt:
                        pass
            elif k == "enum":
                for i, q in enumerate(list(E[s[2]])):
                    E[s[1]] = i
                    v = E["acc"] + q
                    E["acc"] = v - 1000003 * int(v / 1000003)
                    try:
                        go(s[3])
                    except Brk:
                        break
                    except Cnt:
                        pass
            elif k == "wh":
                _, i, lo, hi, off, stp, up, b2, first, c = s
                E[i] = ev(lo)
                while (E[i] + off < ev(hi) if up else E[i] >= 0) and (not c or ev(c)):
                    st[0] += 1
                    if st[0] > 4000:
                        raise Long
                    dl = stp if up else -stp
                    if first:
                        E[i] += dl
                    try:
                        go(b2)
                    except Brk:
                        break
                    if not first:
                        E[i] += dl

    try:
        for r in f["req"]:
            if not ev(r):
                raise Trap
        go(f["b"])
    except Ret:
        pass
    except Trap:
        return "trap"
    except Long:
        return None
    return f"{E['acc']} [{', '.join(str(x) for x in E['zs'])}]"


def sub(a):
    try:
        return subprocess.run([B] + a, capture_output=True, text=True, env=env, timeout=150)
    except subprocess.TimeoutExpired:
        return subprocess.CompletedProcess(a, 124, "", "TIME")


def has_slice(b):
    return any(s[0] == "slice" or any(has_slice(x) for x in s if isinstance(x, list)) for s in b)


def has(b, k):
    return any(s[0] == k or any(has(x, k) for x in s if isinstance(x, list)) for s in b)


tot = {"calls": 0, "trap": 0, "skip": 0, "bad": 0, "check": 0}
for sd in range(S0, S0 + N):
    R = random.Random(sd)
    fs = [gen(R) for _ in range(NF)]
    texts = []
    for i, f in enumerate(fs):
        t = f["t"]
        zero = "[1, 2]"
        req = "".join(f"    requires {ex(f,r)}\n" for r in f["req"]).replace("h.", "h.")
        mk = "    mut k := k0\n" if has(f["b"], "kchg") else "    k := k0\n"
        if f["req"]:
            req = req.replace(" k ", " k0 ")
        show = "{" + ("h.zs" if f["hold"] else "zs") + "}"
        ints = (
            f'[{"h.zs" if f["hold"] else "zs"}[z].to_int() for z in 0..{"h.zs" if f["hold"] else "zs"}.len()]'
            if t != "int"
            else ("h.zs" if f["hold"] else "zs")
        )
        b = "\n".join(src(f, f["b"], 1))
        if f["hold"]:
            s = f"struct H{i}\n    xs List[{t}]\n    ys List[{t}]\n    zs List[{t}]\n\nfn f{i}(mut h H{i}, n int, k0 int) int\n{req}{mk}    mut acc := 1\n{b}\n    acc\n\n"
        else:
            s = f"fn f{i}(xs List[{t}], ys List[{t}], mut zs List[{t}], n int, k0 int) int\n{req}{mk}    mut acc := 1\n{b}\n    acc\n\n"
        s += f'fn w{i}(a int, b int, c int, n int, k int) str\n    xs := [{conv(f,"z * 7 % 50")} for z in 0..a]\n    ys := [{conv(f,"z * 5 % 40 + 1")} for z in 0..b]\n    mut zs := [{conv(f,"z + 2")} for z in 0..c]\n'
        if f["hold"]:
            s += f"    mut h := H{i}(xs: xs, ys: ys, zs: zs)\n    r := f{i}(mut h, n, k)\n    out := h.zs\n"
        else:
            s += f"    r := f{i}(xs, ys, mut zs, n, k)\n    out := zs\n"
        s += '    "{r} {' + ("out" if t == "int" else "[z.to_int() for z in out]") + '}"\n\n'
        texts.append(s)
    p = f"{W}/{sd}.ail"
    open(p, "w").write("".join(texts) + "fn main()\n    print(1)\n")
    r = sub(["check", "--no-fix", p])
    bad = set()
    pos = []
    ln = 1
    for s in texts:
        pos.append((ln, ln + s.count("\n") - 1))
        ln += s.count("\n")
    for l, m in re.findall(r":(\d+):\d+: error\[([^\n]*)", r.stdout + r.stderr):
        for i, (a, b) in enumerate(pos):
            if a <= int(l) <= b:
                if i not in bad:
                    tot["check"] += 1
                    print("CHECK", sd, f"f{i}", l, m[:160])
                bad.add(i)
    calls = []
    exp = []
    for i, f in enumerate(fs):
        if i in bad:
            continue
        for n, a, b, c, k in [
            (0, 0, 0, 0, 0),
            (1, 1, 1, 1, 0),
            (1, 2, 1, 3, 1),
            (4, 4, 4, 4, 0),
            (4, 5, 4, 4, 1),
            (4, 4, 3, 4, 0),
            (5, 4, 5, 9, 2),
            (8, 8, 8, 8, -1),
            (8, 9, 10, 17, 1),
            (17, 17, 17, 17, 2),
            (16, 33, 18, 40, 0),
            (3, 7, 8, 7, 0),
        ]:
            xs = [z * 7 % 50 for z in range(a)]
            ys = [z * 5 % 40 + 1 for z in range(b)]
            zs = [z + 2 for z in range(c)]
            e = run(f, xs, ys, zs, n, k)
            if e is None:
                tot["skip"] += 1
                continue
            calls.append((i, a, b, c, n, k))
            exp.append(e)
            tot["trap"] += e == "trap"
    tot["calls"] += len(calls)
    if not calls:
        continue
    s = "".join(t for i, t in enumerate(texts) if i not in bad) + "fn main()\n"
    for j, (i, a, b, c, n, k) in enumerate(calls):
        s += f'    t{j} := spawn w{i}({a}, {b}, {c}, {n}, {k})\n    r{j} := t{j}.wait() else "trap"\n    print(r{j})\n'
    open(p, "w").write(s)
    r = sub(["run", p])
    o = r.stdout.split("\n")[:-1]
    if r.returncode or o != exp:
        q = [j for j, (x, y) in enumerate(zip(o, exp)) if x != y] or [len(o)]
        tot["bad"] += 1
        for j in q[:3]:
            print(
                "RUN",
                sd,
                "rc",
                r.returncode,
                "fn,a,b,c,n,k",
                calls[j : j + 1],
                "got",
                o[j : j + 1],
                "want",
                exp[j : j + 1],
                r.stderr[:200].replace("\n", " | "),
                flush=True,
            )
print(tot)
sys.exit(1 if tot["bad"] or tot["check"] else 0)
