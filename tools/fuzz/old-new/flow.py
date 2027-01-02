#!/usr/bin/env python3
"""Random control flow (labels, break, continue, return, defer, value blocks that leave) against an interpreter
in this file, and against the rule for a function that ends without a value.

flow.py TREE SEED COUNT: COUNT programs, each with its own seed; a wrong one is printed with its seed.
ERR=1 gives every function an error type; TRAP=1 runs each in a task and lets it trap."""

import tempfile, random, subprocess, sys, os, re

ERR = os.environ.get("ERR") == "1"
TRAP = os.environ.get("TRAP") == "1"
T = sys.argv[1]
B = T + "/.native/ail"
W = os.environ.get("OUT") or tempfile.mkdtemp()
os.makedirs(W, exist_ok=True)
env = dict(os.environ, AIL_ROOT=T, AIL_COMPILER=T + "/compiler", AIL_CHECK_TESTS="0", AIL_FIX="0")


class Br(Exception):
    def __init__(s, l):
        s.l = l


class Co(Exception):
    def __init__(s, l):
        s.l = l


class Tr(Exception):
    pass


class Re(Exception):
    def __init__(s, v):
        s.v = v


def gen(R):
    cnt = [0]
    W_ = [0]

    def new():
        cnt[0] += 1
        return cnt[0]

    def cond(vs, d=1):
        v = R.choice(vs)
        r = R.random()
        if r < 0.15:
            return ("log", new(), cond(vs, 0))
        if r < 0.3 and d:
            return (R.choice(["and", "or"]), cond(vs, 0), cond(vs, 0))
        if r < 0.38 and d:
            return ("not", cond(vs, 0))
        return (
            ("cmp", v, R.choice([">", "<", "=="]), R.randint(0, 3))
            if R.random() < 0.5
            else ("mod", v, R.randint(2, 3))
        )

    def val(vs):
        return ("add", R.choice(vs), R.randint(0, 5)) if R.random() < 0.7 else ("lit", R.randint(0, 9))

    def leave(loops, vs, brk=True):
        k = R.choice(["ret", "br", "br", "co"]) if loops and brk else "ret"
        if k == "ret":
            return ("fail", new()) if ERR and R.random() < 0.3 else ("ret", val(vs))
        l = R.choice([None, None] + [x for x in loops if x])
        return (k, l)

    def block(d, loops, vs, n=None, end=None):
        b = []
        vs = list(vs)
        for _ in range(n or R.randint(1, 4)):
            s = stmt(d, loops, vs)
            b.append(s)
            if s[0] in ("let", "letif", "letmatch", "letelse", "try", "tryelse", "tryblk"):
                vs = vs + [s[1]]
            if s[0] in ("ret", "br", "co", "fail"):
                return b
        if end == True or end is None and R.random() < 0.3:
            b.append(leave(loops, vs))
        return b

    def vblock(d, loops, vs):
        """a block that gives a value or leaves"""
        b = [("log", new())] if R.random() < 0.5 else []
        if R.random() < 0.35:
            return b + [leave(loops, vs)]
        if R.random() < 0.2 and d > 0:
            return b + [("vif", cond(vs), vblock(d - 1, loops, vs), vblock(d - 1, loops, vs))]
        return b + [("val", val(vs))]

    def stmt(d, loops, vs):
        r = R.random()
        if d <= 0 or r < 0.22:
            return ("log", new())
        if TRAP and R.random() < 0.12:
            return ("trap", R.choice(vs), R.randint(0, 3))
        if ERR and R.random() < 0.2:
            v = "v%d" % new()
            q = R.random()
            a = (v, new(), R.choice(vs), R.randint(0, 3))
            if q < 0.4:
                return ("try",) + a
            if q < 0.6:
                return ("tryelse",) + a + (leave(loops, vs),)
            if q < 0.8:
                return ("tryif",) + a + (block(d - 1, loops, vs + [v]), block(d - 1, loops, vs))
            return ("tryblk",) + a + (vblock(d - 1, loops, vs),)
        if r < 0.3:
            return ("set", R.choice(["g", "h"]), val(vs))
        if r < 0.37:
            return ("defer", new())
        if r < 0.52:
            return (
                "if",
                [(cond(vs), block(d - 1, loops, vs)) for _ in range(R.randint(1, 2))],
                block(d - 1, loops, vs) if R.random() < 0.5 else None,
            )
        if r < 0.58:
            return (
                "match",
                R.choice(vs),
                [(i, block(d - 1, loops, vs)) for i in R.sample(range(4), R.randint(1, 2))],
                block(d - 1, loops, vs),
            )
        if r < 0.68:
            l = "l%d" % new() if R.random() < 0.4 else None
            return ("while1", l, new(), block(d - 1, loops + [l], vs))
        if r < 0.74:
            l = "l%d" % new() if R.random() < 0.4 else None
            return ("while", l, new(), cond(vs), block(d - 1, loops + [l], vs))
        if r < 0.83:
            l = "l%d" % new() if R.random() < 0.4 else None
            v = "ix%d" % new()
            return ("for", l, v, R.randint(1, 4), block(d - 1, loops + [l], vs + [v]))
        if r < 0.87:
            if W_[0]:
                return ("log", new())
            W_[0] = 1
            x = block(d - 1, loops, vs)
            W_[0] = 0
            return ("with", x)
        v = "v%d" % new()
        if r < 0.92:
            return ("letif", v, cond(vs), vblock(d - 1, loops, vs), vblock(d - 1, loops, vs))
        if r < 0.96:
            return (
                "letmatch",
                v,
                R.choice(vs),
                [(i, vblock(d - 1, loops, vs)) for i in R.sample(range(4), R.randint(1, 2))],
                vblock(d - 1, loops, vs),
            )
        return ("letelse", v, R.choice(vs), R.randint(0, 3), leave(loops, vs))

    return block(3, [], ["a", "b", "g", "h"], R.randint(2, 5), True if R.random() < 0.35 else False)


def has_break(b, depth_label):
    """break for the loop: unlabelled at depth 0, or labelled with its name anywhere"""
    lab = depth_label

    def st(s, inner):
        k = s[0]
        if k == "br":
            return (s[1] is None and not inner) or (s[1] is not None and s[1] == lab)
        if k == "if":
            return any(bl(x, inner) for _, x in s[1]) or (s[2] is not None and bl(s[2], inner))
        if k == "match":
            return any(bl(x, inner) for _, x in s[2]) or bl(s[3], inner)
        if k == "while1":
            return bl(s[3], True)
        if k == "while":
            return bl(s[4], True)
        if k == "for":
            return bl(s[4], True)
        if k == "with":
            return bl(s[1], inner)
        if k == "letif":
            return bl(s[3], inner) or bl(s[4], inner)
        if k == "vif":
            return bl(s[2], inner) or bl(s[3], inner)
        if k == "letmatch":
            return any(bl(x, inner) for _, x in s[3]) or bl(s[4], inner)
        if k == "letelse":
            return st(s[4], inner)
        if k == "tryelse":
            return st(s[5], inner)
        if k == "tryif":
            return bl(s[5], inner) or bl(s[6], inner)
        if k == "tryblk":
            return bl(s[5], inner)
        return False

    def bl(b, inner):
        return any(st(s, inner) for s in b)

    return bl(b, False)


def div(b):
    return any(dst(s) for s in b)


def dst(s):
    k = s[0]
    if k in ("ret", "br", "co", "fail"):
        return True
    if k == "tryif":
        return div(s[5]) and div(s[6])
    if k == "while1":
        return not has_break(s[3], s[1])
    if k == "if":
        return s[2] is not None and all(div(x) for _, x in s[1]) and div(s[2])
    if k == "match":
        return all(div(x) for _, x in s[2]) and div(s[3])
    if k == "vif":
        return div(s[2]) and div(s[3])
    if k == "letif":
        return div(s[3]) and div(s[4])
    if k == "letmatch":
        return all(div(x) for _, x in s[3]) and div(s[4])
    return False


def unsure(b):
    return any(ust(s) for s in b)


def ust(s):
    k = s[0]
    if k == "with":
        return True
    if k == "tryif":
        return unsure(s[5]) or unsure(s[6])
    if k == "if":
        return any(unsure(x) for _, x in s[1]) or s[2] is not None and unsure(s[2])
    if k == "match":
        return any(unsure(x) for _, x in s[2]) or unsure(s[3])
    return False


def ce(c):
    k = c[0]
    if k == "log":
        return f"see(mut log, {c[1]}, {ce(c[2])})"
    if k in ("and", "or"):
        return f"({ce(c[1])} {k} {ce(c[2])})"
    if k == "not":
        return f"not ({ce(c[1])})"
    if k == "cmp":
        return f"{c[1]} {c[2]} {c[3]}"
    return f"{c[1]} % {c[2]} == 0"


def ve(v):
    return f"{v[1]} + {v[2]}" if v[0] == "add" else str(v[1])


def lv(s):
    return (
        f'return "e{s[1]}"'
        if s[0] == "fail"
        else (
            "return " + ve(s[1])
            if s[0] == "ret"
            else {"br": "break", "co": "continue"}[s[0]] + (" " + s[1] if s[1] else "")
        )
    )


def src(b, i):
    I = "    " * i
    o = ""
    for s in b:
        k = s[0]
        if k == "log":
            o += f"{I}log.push({s[1]})\n"
        elif k == "set":
            o += f"{I}{s[1]} = {ve(s[2])}\n"
        elif k == "defer":
            o += f"{I}defer log.push({s[1]})\n"
        elif k == "trap":
            o += f"{I}small({s[1]}, {s[2]})\n"
        elif k == "try":
            o += f"{I}{s[1]} := may(mut log, {s[2]}, {s[3]}, {s[4]})?\n"
        elif k == "tryelse":
            o += f"{I}{s[1]} := may(mut log, {s[2]}, {s[3]}, {s[4]}) else {lv(s[5])}\n"
        elif k == "tryif":
            o += (
                f"{I}if {s[1]} := may(mut log, {s[2]}, {s[3]}, {s[4]})\n{I}    log.push({s[1]})\n"
                + src(s[5], i + 1)
                + f"{I}else e{s[2]}\n{I}    log.push(e{s[2]}.len())\n"
                + src(s[6], i + 1)
            )
        elif k == "tryblk":
            o += (
                f"{I}{s[1]} := may(mut log, {s[2]}, {s[3]}, {s[4]}) else e{s[2]}\n{I}    log.push(e{s[2]}.len())\n"
                + src(s[5], i + 1)
            )
        elif k in ("ret", "br", "co", "fail"):
            o += I + lv(s) + "\n"
        elif k == "val":
            o += I + ve(s[1]) + "\n"
        elif k == "if":
            for j, (c, x) in enumerate(s[1]):
                o += f'{I}{"elif" if j else "if"} {ce(c)}\n' + src(x, i + 1)
            if s[2] is not None:
                o += I + "else\n" + src(s[2], i + 1)
        elif k == "vif":
            o += f"{I}if {ce(s[1])}\n" + src(s[2], i + 1) + I + "else\n" + src(s[3], i + 1)
        elif k == "match":
            o += (
                f"{I}match {s[1]}\n"
                + "".join(f"{I}    {n} =>\n" + src(x, i + 2) for n, x in s[2])
                + f"{I}    _ =>\n"
                + src(s[3], i + 2)
            )
        elif k in ("while1", "while"):
            o += (
                I
                + (s[1] + ": " if s[1] else "")
                + "while "
                + ("true" if k == "while1" else ce(s[3]))
                + f"\n{I}    log.push({s[2]})\n{I}    if log.len() > 80\n{I}        return -1\n"
                + src(s[-1], i + 1)
            )
        elif k == "for":
            o += I + (s[1] + ": " if s[1] else "") + f"for {s[2]} in 0..{s[3]}\n" + src(s[4], i + 1)
        elif k == "with":
            o += f"{I}with mu as mut q{i}\n{I}    q{i} += 1\n" + src(s[1], i + 1)
        elif k == "letif":
            o += f"{I}{s[1]} := if {ce(s[2])}\n" + src(s[3], i + 1) + I + "else\n" + src(s[4], i + 1)
        elif k == "letmatch":
            o += (
                f"{I}{s[1]} := match {s[2]}\n"
                + "".join(f"{I}    {n} =>\n" + src(x, i + 2) for n, x in s[3])
                + f"{I}    _ =>\n"
                + src(s[4], i + 2)
            )
        elif k == "letelse":
            o += f"{I}{s[1]} := over({s[2]}, {s[3]}) else {lv(s[4])}\n"
    return o


def run(b, a, bb):
    log = []
    V = {"a": a, "b": bb, "g": a, "h": bb}

    def C(c):
        k = c[0]
        if k == "log":
            v = C(c[2])
            log.append(c[1])
            return v
        if k == "and":
            return C(c[1]) and C(c[2])
        if k == "or":
            return C(c[1]) or C(c[2])
        if k == "not":
            return not C(c[1])
        if k == "cmp":
            return eval(f"{V[c[1]]} {c[2]} {c[3]}")
        return V[c[1]] % c[2] == 0

    def X(v):
        return V[v[1]] + v[2] if v[0] == "add" else v[1]

    def may(s):
        log.append(s[2])
        x = V[s[3]]
        return x if x <= s[4] else None

    def L(s):
        if s[0] == "fail":
            raise Re("e%d" % s[1])
        if s[0] == "ret":
            raise Re(X(s[1]))
        raise (Br if s[0] == "br" else Co)(s[1])

    def blk(b):
        ds = []
        r = None
        try:
            for s in b:
                r = S(s, ds)
        finally:
            for n in reversed(ds):
                log.append(n)
        return r

    def once(s, body):
        """False to stop"""
        try:
            blk(body)
        except Br as e:
            if e.l is None or e.l == s[1]:
                return False
            raise
        except Co as e:
            if e.l is None or e.l == s[1]:
                return True
            raise
        return True

    def S(s, ds):
        k = s[0]
        if k == "log":
            log.append(s[1])
        elif k == "set":
            V[s[1]] = X(s[2])
        elif k == "defer":
            ds.append(s[1])
        elif k in ("ret", "br", "co", "fail"):
            L(s)
        elif k == "trap":
            if V[s[1]] > s[2]:
                raise Tr()
        elif k == "try":
            x = may(s)
            if x is None:
                raise Re("e%d" % s[2])
            V[s[1]] = x
        elif k == "tryelse":
            x = may(s)
            if x is None:
                L(s[5])
            V[s[1]] = x
        elif k == "tryblk":
            x = may(s)
            if x is None:
                x = blk([("log", len("e%d" % s[2]))] + s[5])
            V[s[1]] = x
        elif k == "tryif":
            x = may(s)
            if x is None:
                blk([("log", len("e%d" % s[2]))] + s[6])
            else:
                V[s[1]] = x
                blk([("log", x)] + s[5])
        elif k == "val":
            return X(s[1])
        elif k == "if":
            for c, x in s[1]:
                if C(c):
                    blk(x)
                    return
            if s[2] is not None:
                blk(s[2])
        elif k == "vif":
            return blk(s[2] if C(s[1]) else s[3])
        elif k == "match":
            blk(next((x for n, x in s[2] if n == V[s[1]]), s[3]))
        elif k in ("while1", "while"):
            while k == "while1" or C(s[3]):
                log.append(s[2])
                if len(log) > 80:
                    raise Re(-1)
                if not once(s, s[-1]):
                    break
        elif k == "for":
            for i in range(s[3]):
                V[s[2]] = i
                if not once(s, s[4]):
                    break
        elif k == "with":
            blk(s[1])
        elif k == "letif":
            V[s[1]] = blk(s[3] if C(s[2]) else s[4])
        elif k == "letmatch":
            V[s[1]] = blk(next((x for n, x in s[3] if n == V[s[2]]), s[4]))
        elif k == "letelse":
            if V[s[2]] > s[3]:
                V[s[1]] = V[s[2]]
            else:
                L(s[4])

    try:
        blk(b)
        return None
    except Re as e:
        return e.v, log
    except Tr:
        return "trap", log


EL = ".to_str() else e => e" if ERR else ""
HEAD = """fn see(mut log List[int], n int, v bool) bool
    log.push(n)
    v

fn may(mut log List[int], n int, v int, k int) int ! str
    log.push(n)
    if v > k
        return "e{n}"
    v

fn small(v int, k int)
    if v > k
        unreachable("big")

fn put(mut log List[int], n int)
    log.push(n)
    print(n)

fn over(n int, k int) int?
    if n > k then n else none

"""


def adj(t):
    return (
        t.replace("log.push(", "put(mut log, ").replace(
            "fn put(mut log List[int], n int)\n    put(mut log, n)",
            "fn put(mut log List[int], n int)\n    log.push(n)",
        )
        if TRAP
        else t
    )


def sub(a):
    return subprocess.run([B] + a, capture_output=True, text=True, env=env, timeout=150)


tot = [0, 0, 0, 0]
for sd in range(int(sys.argv[2]), int(sys.argv[2]) + int(sys.argv[3])):
    R = random.Random(sd)
    fs = [gen(R) for _ in range(12)]
    p = f"{W}/{sd}.ail"

    def text(i, b):
        return (
            f"fn f{i}(a int, b int, mu Mutex[int], mut log List[int]) int"
            + (" ! str" if ERR else "")
            + f"\n    mut g := a\n    mut h := b\n"
            + src(b, 1)
            + "\n"
        )

    s = HEAD
    pos = []
    for i, b in enumerate(fs):
        x = s.count("\n") + 1
        s += text(i, b)
        pos.append((x, s.count("\n"), i, b))
    open(p, "w").write(s + "fn main()\n    print(1)\n")
    open(f"{W}/{sd}c.ail", "w").write(s + "fn main()\n    print(1)\n")
    r = sub(["check", "--no-fix", p])
    errs = re.findall(r":(\d+):\d+: error\[([\w.]+)\]: ([^\n]*)", r.stdout + r.stderr)
    good = []
    for x, y, i, b in pos:
        e = [(l, c, m) for l, c, m in errs if x <= int(l) <= y]
        tot[0] += 1
        d = div(b)
        # A block whose every branch leaves, used as a value: the check may refuse it (expr.if.4, expr.match.4).
        u = unsure(b) or bool(d and e and all(c in ("expr.if.4", "expr.match.4") for _, c, _ in e))
        if u:
            tot[3] += 1
        if (
            bool(e) != (not d)
            and not u
            or e
            and any(
                c not in ("type.fn.1", "expr.block.2", "expr.if.4", "type.fn.2", "expr.match.4")
                and "return" not in m
                and "value" not in m
                for _, c, m in e
            )
        ):
            print("CHECK", sd, f"f{i}", "diverges", d, e[:2])
            tot[1] += 1
        if not e:
            good.append((i, b))
    if not good:
        continue
    s = HEAD + "".join(text(i, b) for i, b in good) + "fn main()\n    mu := Mutex(0)\n"
    exp = []
    calls = []
    for i, b in good:
        for a in range(4):
            for c in (0, 1, 3):
                e = run(b, a, c)
                calls.append((i, a, c))
                exp.append("NONE" if e is None else f'{e[0]} [{", ".join(map(str,e[1]))}]')
    for i, a, c in calls:
        k = f"{i}_{a}{c}"
        if ERR:
            s += f'    mut l{k} := List[int]()\n    mut r{k} := ""\n    if x := f{i}({a}, {c}, mu, mut l{k})\n        r{k} = "{{x}}"\n    else e\n        r{k} = e\n    print("{{r{k}}} {{l{k}}}")\n'
        else:
            s += f'    mut l{k} := List[int]()\n    r{k} := f{i}({a}, {c}, mu, mut l{k})\n    print("{{r{k}}} {{l{k}}}")\n'
    if TRAP:
        s = HEAD + "".join(
            text(i, b)
            + f"fn w{i}(a int, b int, mu Mutex[int]) str\n    mut l := List[int]()\n"
            + (
                f"    x := f{i}(a, b, mu, mut l) else e => return e\n"
                if ERR
                else f"    x := f{i}(a, b, mu, mut l)\n"
            ).replace("else e => return e", f"else e\n        return e")
            + '    "{x}"\n\n'
            for i, b in good
        )
        s = adj(s) + "fn main()\n"
        ex = []
        for (i, a, c), e in zip(calls, exp):
            k = f"{i}_{a}{c}"
            s += f'    t{k} := spawn w{i}({a}, {c}, Mutex(0))\n    r{k} := t{k}.wait() else "trap"\n    print("= {{r{k}}}")\n'
            v, l = e.split(" [") if e != "NONE" else ("", "")
            ex += [x for x in l.rstrip("]").split(", ") if x] + ["= " + v]
        exp = ex
    open(p, "w").write(s)
    r = sub(["run", p])
    o = r.stdout.split("\n")[:-1]
    if r.returncode or o != exp:
        k = next((k for k, (x, y) in enumerate(zip(o, exp)) if x != y), len(o))
        tot[2] += 1
        print(
            "RUN",
            sd,
            r.returncode,
            "call",
            calls[k : k + 1],
            "got",
            o[k : k + 1],
            "want",
            exp[k : k + 1],
            r.stderr[:300],
        )
print(tot)
sys.exit(1 if tot[1] or tot[2] else 0)
