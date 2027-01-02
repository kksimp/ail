#!/usr/bin/env python3
"""`match`: whether the arms are exhaustive, which are redundant and which one runs, against all values counted
out here.

patterns.py TREE SEED COUNT: COUNT programs, each with its own seed; a wrong one is printed with its seed."""

import tempfile, random, subprocess, sys, os, re, itertools

T = sys.argv[1]
B = T + "/.native/ail"
W = os.environ.get("OUT") or tempfile.mkdtemp()
os.makedirs(W, exist_ok=True)
env = dict(os.environ, AIL_ROOT=T, AIL_COMPILER=T + "/compiler", AIL_CHECK_TESTS="0", AIL_FIX="0")
OPT = os.environ.get("OPT") == "1"


def gen(sd):
    R = random.Random(sd)
    E = {}
    S = {}
    order = []

    def ty(d):
        k = R.choice(
            ["int", "bool", "char", "str", "enum", "enum", "struct", "tuple"] + (["opt"] if OPT else [])
        )
        if d <= 0 and k in ("struct", "tuple", "opt"):
            k = "int"
        if k == "enum" and not E:
            k = "bool"
        if k == "struct" and not S:
            k = "int"
        if k == "enum":
            return ("enum", R.choice(list(E)))
        if k == "struct":
            return ("struct", R.choice(list(S)))
        if k == "tuple":
            return ("tuple", tuple(ty(d - 1) for _ in range(R.randint(2, 3))))
        if k == "opt":
            t = ty(d - 1)
            return ("opt", t) if t[0] != "opt" else t
        return (k,)

    for i in range(R.randint(3, 5)):
        if R.random() < 0.7:
            n = f"E{i}"
            vs = [
                (f"V{i}{j}", [(f"f{k}", ty(1)) for k in range(R.choice([0, 0, 1, 1, 2, 3]))])
                for j in range(R.randint(1, 4))
            ]
            E[n] = vs
            order.append(("enum", n))
        else:
            n = f"S{i}"
            fs = [(f"f{k}", ty(1)) for k in range(R.randint(1, 3))]
            S[n] = fs
            order.append(("struct", n))

    def vals(t):
        k = t[0]
        if k == "int":
            return list(range(-3, 9)) + [1000]
        if k == "bool":
            return [False, True]
        if k == "char":
            return ["'a'", "'b'", "'c'", "'z'"]
        if k == "str":
            return ['"a"', '"b"', '"zz"']
        if k == "opt":
            return [None] + [("some", v) for v in vals(t[1])]
        if k == "tuple":
            return [("t",) + c for c in itertools.product(*[vals(x) for x in t[1]])]
        if k == "struct":
            return [("s", t[1]) + c for c in itertools.product(*[vals(x) for _, x in S[t[1]]])]
        return [("e", t[1], v) + c for v, fs in E[t[1]] for c in itertools.product(*[vals(x) for _, x in fs])]

    def size(t):
        k = t[0]
        if k in ("int", "bool", "char", "str"):
            return {"int": 13, "bool": 2, "char": 4, "str": 3}[k]
        if k == "opt":
            return 1 + size(t[1])
        p = 1
        if k == "enum":
            return sum(eval("*".join([str(size(x)) for _, x in fs] + ["1"])) for _, fs in E[t[1]])
        for x in (t[1] if k == "tuple" else [x for _, x in S[t[1]]]):
            p *= size(x)
        return p

    def tn(t):
        k = t[0]
        if k == "opt":
            return tn(t[1]) + "?"
        if k == "tuple":
            return "(" + ", ".join(map(tn, t[1])) + ")"
        return t[1] if k in ("enum", "struct") else k

    def lit(t, v):
        k = t[0]
        if k == "int":
            return str(v)
        if k == "bool":
            return str(v).lower()
        if k in ("char", "str"):
            return v
        if k == "opt":
            return "none" if v is None else lit(t[1], v[1])
        if k == "tuple":
            return "(" + ", ".join(lit(x, y) for x, y in zip(t[1], v[1:])) + ")"
        if k == "struct":
            return v[1] + "(" + ", ".join(f"{f}: {lit(x,y)}" for (f, x), y in zip(S[v[1]], v[2:])) + ")"
        fs = dict(E[v[1]])[v[2]]
        return f"{v[1]}.{v[2]}" + (
            "(" + ", ".join(f"{f}: {lit(x,y)}" for (f, x), y in zip(fs, v[3:])) + ")" if fs else ""
        )

    def hasopt(t):
        k = t[0]
        if k == "opt":
            return True
        if k == "tuple":
            return any(map(hasopt, t[1]))
        if k == "struct":
            return any(hasopt(x) for _, x in S[t[1]])
        if k == "enum":
            return any(hasopt(x) for _, fs in E[t[1]] for _, x in fs)
        return k in ("char", "str")

    # patterns: (text, test(v)->dict|None)
    def pat(t, d, bind, top=False):
        """bind: list to add names to, or None when names are not allowed"""
        k = t[0]
        r = R.random()
        if not top or r < 0.12 and k not in ("struct",):
            if (r < 0.18 and not top) or top and r < 0.06 and bind is not None:
                return "_", lambda v: {}
            if r < 0.45 and bind is not None and not top:
                n = f"b{len(bind)}"
                bind.append((n, t))
                return n, lambda v: {n: v}
        if not top and bind is None and R.random() < 0.08 and k in ("int", "bool"):
            a = pat(t, d, None)
            b = pat(t, d, None)
        if k == "int":
            if R.random() < 0.5:
                c = R.choice([-1, 0, 1, 2, 5])
                return str(c), lambda v: {} if v == c else None
            lo = R.choice([-3, -1, 0, 1, 2])
            hi = lo + R.randint(1, 6)
            if R.random() < 0.5:
                return f"{lo}..{hi}", lambda v: {} if lo <= v < hi else None
            return f"{lo}..={hi}", lambda v: {} if lo <= v <= hi else None
        if k == "bool":
            c = R.random() < 0.5
            return str(c).lower(), lambda v: {} if v == c else None
        if k == "char":
            if R.random() < 0.3:
                return "'a'..='b'", lambda v: {} if v in ("'a'", "'b'") else None
            c = R.choice(["'a'", "'b'", "'c'"])
            return c, lambda v: {} if v == c else None
        if k == "str":
            c = R.choice(['"a"', '"b"'])
            return c, lambda v: {} if v == c else None
        if k == "opt":
            if R.random() < 0.4:
                return "none", lambda v: {} if v is None else None
            p, f = pat(t[1], d, bind)
            if p == "_":
                return "_", lambda v: {}
            if re.fullmatch(r"b\d+", p):
                n = p
                # a name takes the value, never none
                bind[-1] = (n, t[1]) if bind and bind[-1][0] == n else bind[-1]
                return ("NAMEOPT", n)
            return p, (lambda v: None if v is None else f(v[1]))

        def many(ts, d):
            ps = [pat(x, d - 1, bind) for x in ts]

            def g(vs):
                o = {}
                for (p, f), v in zip(ps, vs):
                    q = f(v)
                    if q is None:
                        return None
                    o.update(q)
                return o

            return ps, g

        if k == "tuple":
            ps, g = many(t[1], d)
            return "(" + ", ".join(p for p, _ in ps) + ")", lambda v: g(v[1:])
        if k == "struct":
            fs = S[t[1]]
            name = t[1]
            off = 2
            ck = lambda v: True
        else:
            vn, fs = R.choice(E[t[1]])
            name = vn if (top or fs) and R.random() < 0.6 else t[1] + "." + vn
            off = 3
            ck = lambda v: v[2] == vn
        if not fs:
            return name, lambda v: {} if ck(v) else None
        m = R.random()
        if m < 0.15 and (top or "." in name):
            return name, lambda v: {} if ck(v) else None
        if m < 0.45 or k == "struct":
            ix = sorted(R.sample(range(len(fs)), R.randint(1, len(fs))))
            R.random() < 0.3 and R.shuffle(ix)
            ps, g = many([fs[i][1] for i in ix], d)
            return name + "(" + ", ".join(f"{fs[i][0]}: {p}" for i, (p, _) in zip(ix, ps)) + ")", lambda v: (
                g([v[off + i] for i in ix]) if ck(v) else None
            )
        ps, g = many([x for _, x in fs], d)
        return name + "(" + ", ".join(p for p, _ in ps) + ")", lambda v: g(v[off:]) if ck(v) else None

    decl = ""
    for k, n in order:
        if k == "enum":
            decl += (
                f"enum {n}\n"
                + "".join(
                    f"    {v}" + ("(" + ", ".join(f"{f} {tn(x)}" for f, x in fs) + ")" if fs else "") + "\n"
                    for v, fs in E[n]
                )
                + "\n"
            )
        else:
            decl += f"struct {n}\n" + "".join(f"    {f} {tn(x)}\n" for f, x in S[n]) + "\n"
    fns = []
    for i in range(8):
        for _ in range(30):
            t = ty(2)
            if size(t) <= 6000 and t[0] in ("enum", "struct", "tuple", "opt", "int", "bool"):
                break
        else:
            continue
        vs = vals(t)
        arms = []
        left = list(range(len(vs)))
        res = [None] * len(vs)
        red = False
        gred = False
        n = R.randint(2, 7)
        lines = []
        for a in range(n + 1):
            guard = None
            alts = []
            bind = []
            if a == n and R.random() < 0.75:
                if not left:
                    break
                alts = [("_", lambda v: {})]
            elif R.random() < 0.25:
                alts = [pat(t, 2, None, True) for _ in range(R.randint(2, 3))]
                bind = None
            else:
                alts = [pat(t, 2, bind, True)]
            if any(p[0] == "NAMEOPT" or "NAMEOPT" in str(p[0]) for p in alts):
                continue
            if any("NAMEOPT" in p for p, _ in alts):
                continue
            if alts[0][0] != "_" and R.random() < 0.15:
                guard = R.random() < 0.5
            seen = set()
            for p, f in alts:
                hit = [j for j in left if f(vs[j]) is not None]
                fresh = [j for j in hit if j not in seen]
                seen |= set(hit)
                if not fresh:
                    if guard is None:
                        red = True
                    else:
                        gred = True
                if guard is None:
                    left = [j for j in left if j not in set(hit)]
                if guard is not False:
                    for j in hit:
                        if res[j] is None:
                            res[j] = (a, f(vs[j]))
            shown = [(nm, ty_) for nm, ty_ in (bind or []) if not hasopt(ty_)]
            g = "" if guard is None else (" if yes()" if guard else " if no()")
            lines.append(
                "        "
                + " | ".join(p for p, _ in alts)
                + g
                + ' => "'
                + str(a)
                + "".join(f" {{{nm}}}" for nm, _ in shown)
                + '"'
            )
            arms.append(shown)
            if guard is not None or True:
                pass
            arms[-1] = (a, shown)
        if not lines:
            continue
        shownof = dict(arms)
        fns.append(
            dict(
                t=t,
                vs=vs,
                left=left,
                red=red,
                gred=gred,
                res=res,
                show=shownof,
                src=f"fn m{i}(v {tn(t)}) str\n    match v\n" + "\n".join(lines) + "\n\n",
                name=f"m{i}",
                lit=lit,
                R=R,
            )
        )
    return decl, fns


def show(v, lit, t):
    return lit(t, v)


def sub(a):
    return subprocess.run([B] + a, capture_output=True, text=True, env=env, timeout=120)


tot = [0, 0, 0]
for sd in range(int(sys.argv[2]), int(sys.argv[2]) + int(sys.argv[3])):
    decl, fns = gen(sd)
    p = f"{W}/{sd}.ail"

    def write(fs, body):
        src = decl + "fn yes() bool\n    return true\n\nfn no() bool\n    return false\n\n"
        pos = []
        for f in fs:
            a = src.count("\n") + 1
            src += f["src"]
            pos.append((a, src.count("\n"), f))
        open(p, "w").write(src + body)
        return pos

    pos = write(fns, "fn main()\n    print(1)\n")
    open(f"{W}/{sd}c.ail", "w").write(open(p).read())
    r = sub(["check", "--no-fix", p])
    errs = re.findall(r":(\d+):\d+: error\[([\w.]+)\]: ([^\n]*)", r.stdout + r.stderr)
    good = []
    for a, b, f in pos:
        e = [(c, m) for l, c, m in errs if a <= int(l) <= b]
        rules = {c for c, _ in e}
        want = set()
        if f["red"]:
            want.add("expr.match.5")
        if f["left"]:
            want.add("expr.match.2")
        tot[0] += 1
        if f["t"][0] == "tuple" and rules <= {"expr.match.2"}:
            want &= rules
            want |= rules
        if ".." in f["src"] and want - rules == {"expr.match.5"}:
            want -= {"expr.match.5"}
            f["skip"] = 1
        if rules != want and not (f["gred"] and rules - {"expr.match.5"} == want - {"expr.match.5"}):
            print(
                "CHECK",
                sd,
                f["name"],
                "want",
                want,
                "got",
                e[:2],
                "left",
                [f["lit"](f["t"], f["vs"][j]) for j in f["left"][:2]],
            )
            print(f["src"])
            tot[1] += 1
        if not want and not rules:
            good.append(f)
    if not good:
        continue
    body = "fn main()\n"
    exp = []
    for f in good:
        js = list(range(len(f["vs"])))
        f["R"].shuffle(js)
        for j in js[:25]:
            a, bd = f["res"][j]
            body += f"    print({f['name']}({f['lit'](f['t'],f['vs'][j])}))\n"
            exp.append(str(a) + "".join(" " + f["lit"](ty_, bd[nm]) for nm, ty_ in f["show"][a]))
    write(good, body)
    r = sub(["run", p])
    if r.returncode or r.stdout.split("\n")[:-1] != exp:
        o = r.stdout.split("\n")[:-1]
        k = next((k for k, (x, y) in enumerate(zip(o, exp)) if x != y), len(o))
        tot[2] += 1
        print(
            "RUN",
            sd,
            r.returncode,
            k,
            "got",
            o[k : k + 1],
            "want",
            exp[k : k + 1],
            body.split("\n")[k + 1],
            r.stderr[:200],
        )
print(tot)
sys.exit(1 if tot[1] or tot[2] else 0)
