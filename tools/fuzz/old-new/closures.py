#!/usr/bin/env python3
"""Function literals and local functions: what they hold when the locals change later, against a Python twin.

closures.py TREE SEED COUNT: COUNT programs, each with its own seed; a wrong one is printed with its seed."""

import tempfile, random, subprocess, sys, os

T = sys.argv[1]
B = T + "/.native/ail"
W = os.environ.get("OUT") or tempfile.mkdtemp()
os.makedirs(W, exist_ok=True)
env = dict(os.environ, AIL_ROOT=T, AIL_COMPILER=T + "/compiler", AIL_CHECK_TESTS="0", AIL_FIX="0")
AH = """struct In
    k int
    ys List[int]

struct S
    n int
    xs List[int]
    inn In

fn mk(a int) S
    S(n: a, xs: [a, a + 1], inn: In(k: a * 2, ys: [a + 3]))

fn total(s S) int
    s.n + s.xs.sum() * 2 + s.inn.k * 3 + s.inn.ys.sum() * 5

fn S.sum(self, x int) int
    self.n * x + self.xs.len()

fn S.each(mut self, f fn(int) int) int
    self.n += 1
    self.xs.push(self.n)
    t := f(self.n)
    self.inn.ys[0] = t
    self.inn.k += 1
    t + f(1)

fn S.adder(self, c int) fn(int) int
    |x| x + self.n + self.xs[self.xs.len() - 1] + 0 * c

fn S.grow(mut self, c int) int
    f := |x int| x + self.n + self.xs.len() + self.inn.ys[0]
    self.n += c
    self.inn.ys[0] += c
    u := f(1)
    self.xs.push(u)
    u + f(2)

fn S.local(self, c int) int
    fn g(x int) int
        if x <= 0
            return self.n
        self.inn.k + g(x - 1)
    g(c) + self.xs.len()

fn apply(f fn(int) int, x int) int
    f(x)

fn push_both(mut xs List[int], f fn(int) int) int
    xs.push(5)
    t := f(2)
    xs[0] = t
    t * 2 + f(3)

fn bump(mut a int, f fn(int) int) int
    a += 3
    t := f(a)
    a += t % 5
    t + f(0)

fn change(mut s S, f fn(int) int) int
    s.n += 4
    s.inn.ys.push(s.n)
    t := f(s.n)
    s.xs = [t % 7]
    t + f(1)

fn cell(r ref S, f fn(int) int) int
    r.n += 2
    r.xs.push(1)
    t := f(r.n)
    r.inn.ys[0] = t % 11
    t + f(1)

fn held(p S, r ref S) int
    f := |x int| x + p.n * 2 + p.xs.len() + p.inn.ys[0]
    u := f(1)
    r.n += 7
    r.xs.push(2)
    r.inn.ys[0] += 3
    u * 10 + f(1)

fn held_in(p S, mut q S, g fn(int) int) int
    f := |x int| x + p.n * 2 + p.xs.sum() + g(x)
    u := f(1)
    q.n += 7
    q.xs.push(2)
    u * 10 + f(1)

fn make(s S, a int) fn(int) int
    mut t := s
    t.n += a
    f := |x int| x * a + t.n + t.xs.len() + s.inn.k
    t.n = 0
    f

fn pair(f fn(int) int, g fn(int) int) fn(int) int
    |x| f(g(x)) + 1

struct Keep
    f fn(int) int
    n int

"""
PH = """
import copy,sys,math
def tm(a,b): return int(math.fmod(a,b))
D=copy.deepcopy
class O:
    def __init__(s,**k): s.__dict__.update(k)
    def sum(s,x): return s.n*x+len(s.xs)
    def each(s,f):
        s.n+=1;s.xs.append(s.n);t=f(s.n);s.inn.ys[0]=t;s.inn.k+=1;return t+f(1)
    def adder(s,c):
        s=D(s);return lambda x:x+s.n+s.xs[-1]
    def grow(s,c):
        h=D(s);f=lambda x:x+h.n+len(h.xs)+h.inn.ys[0]
        s.n+=c;s.inn.ys[0]+=c;u=f(1);s.xs.append(u);return u+f(2)
    def local(s,c): return (s.inn.k*c if c>0 else 0)+s.n+len(s.xs)
def mk(a): return O(n=a,xs=[a,a+1],inn=O(k=a*2,ys=[a+3]))
def total(s): return s.n+sum(s.xs)*2+s.inn.k*3+sum(s.inn.ys)*5
def apply(f,x): return f(x)
def push_both(xs,f):
    xs.append(5);t=f(2);xs[0]=t;return t*2+f(3)
def bump(box,name,f):
    box[name]+=3;t=f(box[name]);box[name]+=tm(t,5);return t+f(0)
def change(s,f):
    s.n+=4;s.inn.ys.append(s.n);t=f(s.n);s.xs=[tm(t,7)];return t+f(1)
def cell(r,f):
    r.n+=2;r.xs.append(1);t=f(r.n);r.inn.ys[0]=tm(t,11);return t+f(1)
def held(p,r):
    p=D(p);f=lambda x:x+p.n*2+len(p.xs)+p.inn.ys[0]
    u=f(1);r.n+=7;r.xs.append(2);r.inn.ys[0]+=3;return u*10+f(1)
def held_in(p,q,g):
    p=D(p);f=lambda x:x+p.n*2+sum(p.xs)+g(x)
    u=f(1);q.n+=7;q.xs.append(2);return u*10+f(1)
def make(s,a):
    s=D(s);n=s.n+a;return lambda x:x*a+n+len(s.xs)+s.inn.k
def pair(f,g): return lambda x:f(g(x))+1
V={}
"""


def gen(sd):
    R = random.Random(sd)
    A = []
    P = []
    vars = {"int": ["a", "b"], "list": ["xs"], "s": ["s", "t"], "ref": ["r"], "fn": [], "fns": [], "keep": []}
    cnt = [0]
    ro = set()

    def new(p):
        cnt[0] += 1
        return f"{p}{cnt[0]}"

    def ex(d, cap, x=True):
        """int expression over the locals: (ail, python); python locals are V['name'] or c['name'] in a literal"""
        q = "c" if cap is not None else "V"

        def v(n):
            if cap is not None:
                cap.add(n)
            return f"{q}['{n}']"

        k = R.randint(0, 13)
        if d > 0 and R.random() < 0.55:
            a1, p1 = ex(d - 1, cap, x)
            a2, p2 = ex(d - 1, cap, x)
            o = R.choice(["+", "+", "-"])
            if R.random() < 0.15:
                return f"(if {a1} > {a2} then {a1} else {a2})", f"({p1} if {p1} > {p2} else {p2})"
            return f"({a1} {o} {a2})", f"({p1} {o} {p2})"
        if k <= 2 and x:
            return "x", "x"
        if k <= 4:
            n = R.choice(vars["int"])
            return n, v(n)
        if k == 5:
            n = R.choice(vars["list"])
            return R.choice(
                [(f"{n}.len()", f"len({v(n)})"), (f"{n}[0]", f"{v(n)}[0]"), (f"{n}.sum()", f"sum({v(n)})")]
            )
        if k == 6 and vars["fn"]:
            n = R.choice(vars["fn"])
            a1, p1 = ex(0, cap, x)
            return f"{n}({a1})", f"{v(n)}({p1})"
        if k == 7 and vars["keep"]:
            n = R.choice(vars["keep"])
            return f"{n}.n", f"{v(n)}.n"
        n = R.choice(vars["s"] + vars["ref"])
        w = v(n)
        return R.choice(
            [
                (f"{n}.n", f"{w}.n"),
                (f"{n}.xs[0]", f"{w}.xs[0]"),
                (f"{n}.xs.len()", f"len({w}.xs)"),
                (f"{n}.inn.k", f"{w}.inn.k"),
                (f"{n}.inn.ys[0]", f"{w}.inn.ys[0]"),
                (f"{n}.inn.ys.sum()", f"sum({w}.inn.ys)"),
                (f"total({n})", f"total({w})"),
                (f"{n}.sum(2)", f"{w}.sum(2)"),
            ]
        )

    def lit(params="x", typed=True):
        cap = set()
        a, p = ex(2, cap)
        c = ",".join(
            f"'{n}':" + (f"V['{n}']" if n in vars["ref"] + vars["fn"] else f"D(V['{n}'])")
            for n in sorted(cap)
        )
        return f'|x{" int" if typed else ""}| {a}', f"(lambda c: lambda x: {p})({{{c}}})"

    def fnv():
        """a function value"""
        r = R.random()
        if r < 0.3 and vars["fn"]:
            n = R.choice(vars["fn"])
            return n, f"V['{n}']"
        if r < 0.4:
            n = R.choice(vars["s"])
            a, p = ex(0, None, False)
            return f"{n}.adder({a})", f"V['{n}'].adder({p})"
        if r < 0.5:
            n = R.choice(vars["s"])
            a, p = ex(0, None, False)
            return f"make({n}, {a})", f"make(V['{n}'],{p})"
        if r < 0.57:
            a, p = fnv()
            b, q = fnv()
            return f"pair({a}, {b})", f"pair({p},{q})"
        return lit(typed=False)

    def val():
        return ex(1, None, False)

    def mut(I, J):
        k = R.randint(0, 10)
        a, p = val()
        s = R.choice(vars["s"] + vars["ref"])
        w = f"V['{s}']"
        if k == 0:
            n = R.choice(["a", "b"])
            A.append(f"{I}{n} = ({a}) % 50")
            P.append(f"{J}V['{n}'] = tm({p},50)")
        elif k == 1:
            A.append(f"{I}xs.push({a})")
            P.append(f"{J}V['xs'].append({p})")
        elif k == 2:
            A.append(f"{I}xs[0] = {a}")
            P.append(f"{J}V['xs'][0] = {p}")
        elif k == 3:
            A.append(f"{I}{s}.n += {a}")
            P.append(f"{J}t_={p}; {w}.n += t_")
        elif k == 4:
            A.append(f"{I}{s}.xs.push({a})")
            P.append(f"{J}{w}.xs.append({p})")
        elif k == 5:
            A.append(f"{I}{s}.inn.ys[0] = {a}")
            P.append(f"{J}{w}.inn.ys[0] = {p}")
        elif k == 6:
            A.append(f"{I}{s}.inn.k -= {a}")
            P.append(f"{J}{w}.inn.k -= {p}")
        elif k == 7:
            s = R.choice(vars["s"])
            A.append(f"{I}{s} = mk({a})")
            P.append(f"{J}V['{s}'] = mk({p})")
        elif k == 8:
            q = R.choice(vars["s"])
            A.append(f"{I}{s}.inn = {q}.inn")
            P.append(f"{J}{w}.inn = D(V['{q}'].inn)")
        elif k == 9:
            A.append(f"{I}xs = {s}.xs")
            P.append(f"{J}V['xs'] = D({w}.xs)")
        else:
            s = R.choice(vars["s"])
            A.append(f"{I}print({s}.grow(2))")
            P.append(f"{J}print(V['{s}'].grow(2))")

    def stmt(d, I, J):
        r = R.random()
        if r < 0.3:
            return mut(I, J)
        if r < 0.5:
            n = new("f")
            a, p = lit() if R.random() < 0.7 else fnv()
            if a[0] == "|" and "x int" not in a:
                a, p = lit()
            A.append(f"{I}{n} := {a}")
            P.append(f"{J}V['{n}'] = {p}")
            vars["fn"].append(n)
            return
        if r < 0.57:
            n = new("g")
            cap = set()
            a, p = ex(2, cap)
            a2, p2 = ex(1, cap)
            c = ",".join(
                f"'{q}':" + (f"V['{q}']" if q in vars["ref"] + vars["fn"] else f"D(V['{q}'])")
                for q in sorted(cap)
            )
            A.append(
                f"{I}fn {n}(x int) int\n{I}    if x > 9\n{I}        return {a2}\n{I}    y := {a}\n{I}    y + 1"
            )
            P.append(f"{J}V['{n}'] = (lambda c: lambda x: ({p2}) if x > 9 else ({p})+1)({{{c}}})")
            vars["fn"].append(n)
            return
        if r < 0.75 and vars["fn"]:
            n = R.choice(vars["fn"])
            a, p = val()
            A.append(f"{I}print({n}({a}))")
            P.append(f"{J}print(V['{n}']({p}))")
            return
        if r < 0.93:
            a, p = fnv()
            k = R.randint(0, 7)
            s = R.choice(vars["s"])
            o = R.choice(vars["s"])
            w = f"V['{s}']"
            x, y = [
                (f"push_both(mut xs, {a})", f"push_both(V['xs'],{p})"),
                (f"bump(mut a, {a})", f"bump(V,'a',{p})"),
                (f"change(mut {s}, {a})", f"change({w},{p})"),
                (f"cell(r, {a})", f"cell(V['r'],{p})"),
                (f"held(r, r)", f"held(V['r'],V['r'])"),
                (
                    f'held_in({"t" if s=="s" else "s"}, mut {s}, {a})',
                    f"""held_in(V['{"t" if s=="s" else "s"}'],{w},{p})""",
                ),
                (f"{s}.each({a})", f"{w}.each({p})"),
                (f"apply({a}, {s}.local(3))", f"apply({p},{w}.local(3))"),
            ][k]
            A.append(f"{I}print({x})")
            P.append(f"{J}print({y})")
            return
        if d > 0:
            n = new("fs")
            i = new("ix")
            m = R.randint(2, 3)
            A.append(f"{I}mut {n} := List[fn(int) int]()\n{I}for {i} in 0..{m}")
            P.append(f"{J}{n}=[]\n{J}for {i} in range({m}):\n{J}    V['{i}']={i}")
            sv = {k: list(v) for k, v in vars.items()}
            vars["int"].append(i)
            for _ in range(R.randint(1, 3)):
                stmt(0, I + "    ", J + "    ")
            a, p = fnv()
            A.append(f"{I}    {n}.push({a})")
            P.append(f"{J}    {n}.append({p})")
            if R.random() < 0.5:
                mut(I + "    ", J + "    ")
            vars.clear()
            vars.update(sv)
            if R.random() < 0.5:
                mut(I, J)
            A.append(f"{I}print([f(1) for f in {n}])")
            P.append(f"{J}print([f(1) for f in {n}])")
            return
        mut(I, J)

    for _ in range(R.randint(10, 22)):
        stmt(1, "    ", "")
    A += ['    print("{a} {b} {xs} {total(s)} {total(t)} {total(r)}")']
    P += ["print(V['a'],V['b'],V['xs'],total(V['s']),total(V['t']),total(V['r']))"]
    return (
        AH
        + "fn main()\n    mut a := 1\n    mut b := 2\n    mut xs := [4, 5]\n    mut s := mk(3)\n    mut t := mk(1)\n    r := ref mk(2)\n"
        + "\n".join(A)
        + "\n",
        PH
        + "import math\ndef tm(a,b): return int(math.fmod(a,b))\nV.update(a=1,b=2,xs=[4,5],s=mk(3),t=mk(1),r=mk(2))\n"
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
            k = "trap" if "num.over" in r.stderr or "expr.arith" in r.stderr else "BAD"
            if k == "BAD":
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
                )
    tot[k] = tot.get(k, 0) + 1
print(tot)
sys.exit(1 if tot.get("BAD") or tot.get("check") else 0)
