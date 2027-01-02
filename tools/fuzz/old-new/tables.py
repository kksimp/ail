#!/usr/bin/env python3
"""Writes three tables of small programs, one per way to combine a feature with a place, for compare.py.

tables.py DIR [errors|references|conversions]

errors       an error of every kind, from every kind of callee, used in every way in its handler, in
             functions of every result type. The first line names what the spec wants for n = 1 and 2.
references   every method that takes an element, on every container, with elements that are references,
             optionals and `any Trait`.
conversions  every place where a value becomes a `T?` or an `any Trait`.

Combinations the check refuses are written too: compare.py skips a program the old compiler refuses."""

import itertools
import os
import sys

HEAD = """error struct Fail "fail {self.n}"
    n int

error struct A "a {self.n}"
    n int

error enum B
    One(n int) "b"
    Two "b2"

"""


def raising(kind):  # the body of the callee
    if kind == "T":
        return (
            "int ! str",
            '    if n == 1\n        return "text {n}"\n    if n == 2\n        return "more {n}"\n    n\n',
        )
    if kind == "TP":
        return (
            "int ! str",
            '    if n == 1\n        return "text {n}"\n    low(n)?\n',
        )  # passes on a typed error
    if kind == "F":
        return (
            "int ! Fail",
            "    if n == 1\n        return Fail(n: n)\n    if n == 2\n        return Fail(n: n)\n    n\n",
        )
    if kind == "U":
        return (
            "int ! A | B",
            "    if n == 1\n        return A(n: n)\n    if n == 2\n        return B.One(n: n)\n    n\n",
        )
    if kind == "SF":
        return "str ! Fail", '    if n > 0\n        return Fail(n: n)\n    "val {n}"\n'
    if kind == "SU":
        return (
            "str ! A | B",
            '    if n == 1\n        return A(n: n)\n    if n == 2\n        return B.One(n: n)\n    "val {n}"\n',
        )
    if kind == "SS":
        return "str ! str", '    if n > 0\n        return "text {n}"\n    "val {n}"\n'
    if kind == "IT":
        return "! int", "    if n > 0\n        return inner(n)\n    n\n"
    if kind == "I":
        return (
            "! int",
            "    if n == 1\n        return A(n: n)\n    if n == 2\n        return Fail(n: n)\n    n\n",
        )


ERRT = {
    "T": "str",
    "TP": "str",
    "F": "Fail",
    "U": "A|B",
    "SF": "Fail",
    "SU": "A|B",
    "SS": "-",
    "I": "A|Fail",
    "IT": "str",
}
CALLEE = ["T", "TP", "F", "U", "SF", "SU", "SS", "I", "IT"]
VIA = ["fn", "method", "generic", "closure", "trait", "iflet"]
AROUND = {
    "sF": ("str ! Fail", '"ok {x}"'),
    "ss": ("str ! str", '"ok {x}"'),
    "is": ("int ! str", "7"),
    "iF": ("int ! Fail", "7"),
    "iI": ("! int", "7"),
    "iU": ("int ! A | B", "7"),
    "sU": ("str ! A | B", '"ok {x}"'),
    "s": ("str", '"ok {x}"'),
    "sI": ("! str", '"ok {x}"'),
    "u": ("", None),
    "uF": ("! Fail", None),
    "sAF": ("str ! A | Fail | B", '"ok {x}"'),
}
USE = {
    "return": ["return err"],
    "last": ["err"],
    "second": ["y := err", "return y"],
    "second_last": ["y := err", "y"],
    "mut": ["mut y := err", "return y"],
    "text": ['return "<{err}>"'],
    "text_last": ['"<{err}>"'],
    "list": ["ys := [err]", "return ys[0]"],
    "list_text": ["ys := [err, err]", 'return "{ys} {ys.len()}"'],
    "tuple": ["y := (err, 1)", "return y.0"],
    "map_print": ['print({"k": err})', 'return "m"'],
    "id": ["return id(err)"],
    "id_last": ["id(err)"],
    "iff": ["return if n == 1 then err else err"],
    "match_ty": ["return match err", '    A => "is A"', '    B => "is B"'],
    "match_text": ["return match err", '    "text 1" => "first"', '    _ => "other {err}"'],
    "try": ["z := low(n)?", 'return "low {z}"'],
    "try_ret": ["_ := low(0)?", "return err"],
    "nested": ["_ := low(n) else e2", "    return err", "return err"],
    "nested2": ["_ := low(n) else e2", "    return e2", "return err"],
    "plus": ['return "{err}".to_upper()'],
    "len": ['return "{"{err}".len()}"'],
    "print": ["print(err)", 'return "p"'],
    "print_only": ['print("h {err}")'],
    "closure": ["f := || err", "return f()"],
}


def prog(c, v, a, u):
    ret, body = raising(c)
    at, end = AROUND[a]
    s = HEAD
    if c == "IT":
        s += "fn inner(n int) " + raising("T")[0] + "\n" + raising("T")[1] + "\n"
    s += "fn id[T](v T) T\n    v\n\nfn low(n int) int ! A\n    if n == 2\n        return A(n: 20)\n    n\n\n"
    if v in ("fn", "closure", "iflet"):
        s += f"fn callee(n int) {ret}\n{body}\n"
        call = "callee(n)"
    if v == "closure":
        pre = "    f0 := |k int| callee(k)\n"
        call = "f0(n)"
    else:
        pre = ""
    if v == "method":
        s += f"struct H\n    q int\n\nfn H.callee(self, n int) {ret}\n{body}\n"
        call = "H(q: 1).callee(n)"
    if v == "generic":
        s += f"fn callee[T](t T, n int) {ret}\n{body}\n"
        call = 'callee("t", n)'
    if v == "trait":
        ind = "".join("    " + l + "\n" for l in body.rstrip("\n").split("\n"))
        s += f"trait Calls\n    fn callee(self, n int) {ret}\n\nstruct H\n    q int\n\nimpl Calls for H\n    fn callee(self, n int) {ret}\n{ind}\nfn box() any Calls\n    H(q: 1)\n\n"
        call = "box().callee(n)"
    use = USE[u]
    if at in ("", "! Fail"):
        use = (
            [
                (
                    l
                    if not l.startswith("return ")
                    else ("print(" + l[7:] + ")" if "match" not in l else "w := " + l[7:])
                )
                for l in use
            ]
            if at == ""
            else use
        )
    s += f'fn around(n int){" "+at if at else ""}\n{pre}'
    if v == "iflet":
        s += (
            f"    if x := {call}\n        "
            + (end if end else 'print("ok {x}")')
            + "\n    else err\n"
            + "".join("        " + l + "\n" for l in use)
        )
    else:
        if end:
            s += (
                f"    x := {call} else err\n"
                + "".join("        " + l + "\n" for l in use)
                + "    "
                + end
                + "\n"
            )
        else:
            s += (
                f"    _ := {call} else err\n"
                + "".join("        " + l + "\n" for l in use)
                + (
                    ""
                    if u in ("last", "second_last", "id_last")
                    else "        return\n" if not use[-1].strip().startswith("return") else ""
                )
                + '    print("end")\n'
            )
    s += "\nfn main()\n    for n in [0, 1, 2]\n"
    if "!" in at:
        if end:
            s += '        r := around(n) else e\n            print("E {e}")\n            continue\n        print("V {r}")\n'
        else:
            s += '        around(n) else e\n            print("E {e}")\n'
    elif end:
        s += '        print("V {around(n)}")\n'
    else:
        s += "        around(n)\n"
    return s


def want(c, a, u):
    """what the spec gives for the error cases n = 1, 2, or None when I do not work it out"""
    et = ERRT[c]
    at = AROUND[a][0]
    txt = {
        "T": ["text 1", "more 2"],
        "TP": ["text 1", "a 20"],
        "F": ["fail 1", "fail 2"],
        "SF": ["fail 1", "fail 2"],
        "U": ["a 1", "b"],
        "SU": ["a 1", "b"],
        "IT": ["text 1", "more 2"],
        "I": ["a 1", "fail 2"],
    }.get(c)
    if u in (
        "return",
        "last",
        "second",
        "second_last",
        "mut",
        "list",
        "tuple",
        "id",
        "id_last",
        "iff",
        "closure",
    ):
        if a == "s":
            return [f"V {t}" for t in txt] if et == "str" else None
        if a in ("sF", "sU", "sI", "sAF"):
            return [(f"V {t}" if et == "str" else f"E {t}") for t in txt]
        if a in ("is", "iF", "iU", "uF", "iI"):
            return [f"E {t}" for t in txt]
    if u in ("text", "text_last") and a in ("sF", "sU", "sI", "s", "sAF"):
        return [f"V <{t}>" for t in txt]
    if u in ("text",) and a == "is":
        return [f"E <{t}>" for t in txt]
    return None


def fits(c, a, u):
    """a handler's last value is a value the function gives or an error it names"""
    if u not in ("last", "second_last", "id_last"):
        return True
    ret = AROUND[a][0]
    value, _, names = ret.partition("!")
    kinds = ERRT[c].split("|")
    if kinds == [value.strip()]:
        return True
    # `! int` and `! str` give that value and infer their errors
    return ret in ("! int", "! str") or set(kinds) <= set(names.strip().split(" | "))


def errors():
    jobs = [
        x
        for x in itertools.product(CALLEE, VIA, AROUND, USE)
        if x[0] != "SS"
        and x[2] != "ss"
        and x[3] not in ("plus", "len", "print_only")
        and (x[1] in ("fn", "iflet") or x[3] in ("return", "second", "text", "match_text", "last"))
    ]
    jobs = [
        x
        for x in jobs
        if not (
            x[0] in ("TP", "IT")
            and x[3] not in ("return", "second", "last", "text", "list", "match_text", "try_ret")
        )
        and fits(x[0], x[2], x[3])
        and not (x[2] in ("sAF", "iI") and x[0] not in ("T", "U", "I"))
    ]
    for job in jobs:
        answer = want(job[0], job[2], job[3])
        note = "# want " + " | ".join(answer) + "\n" if answer else ""
        yield "error_" + "_".join(job), note + prog(*job)


ELEMENTS = {
    "refP": ("ref P", "ref P(x: 1)", "ref P(x: 2)"),
    "refPo": ("ref P?", "ref P(x: 1)", "ref P(x: 2)"),
    "refio": ("ref int?", "ref 1", "ref 2"),
    "refi": ("ref int", "ref 1", "ref 2"),
    "any": ("any T", "P(x: 1)", "P(x: 2)"),
    "P": ("P", "ref P(x: 1)", "ref P(x: 2)"),
    "int": ("int", "ref 1", "ref 2"),
    "Po": ("P?", "ref P(x: 1)", "ref P(x: 2)"),
    "io": ("int?", "ref 1", "ref 2"),
}
METHODS = {
    "List": {
        "push": "c.push(r)",
        "insert": "c.insert(0, r)",
        "set": "c.push(q)\n    c[0] = r",
        "insert_ri": "c.push(q)\n    k := ref 1\n    c.insert(k, r)",
        "swap_ri": "c.push(q)\n    c.push(r)\n    k := ref 1\n    c.swap(0, k)",
        "set_ri": "c.push(q)\n    k := ref 0\n    c[k] = r",
        "index_of": 'c.push(q)\n    c.push(r)\n    print("{c.index_of(r)}")',
        "contains": "c.push(r)\n    print(c.contains(r))",
        "fill": "c.push(q)\n    c.fill(r)",
        "resize": "c.resize(2, r)",
        "get_or": "c.push(c.get(5) else r)",
        "remove": "c.push(r)\n    c.remove(r)\n    print(c.len())",
        "count": "c.push(r)\n    print(c.count(r))",
        "last_index_of": 'c.push(r)\n    print("{c.last_index_of(r)}")',
        "extend": "c.extend([r, q])",
        "lit": "c = [r, q]",
        "filled": "c = List.filled(2, r)",
        "repeat": "c = [r].repeat(2)",
    },
    "Deque": {
        "push_back": "c.push_back(r)",
        "push_front": "c.push_front(r)",
        "set": "c.push_back(q)\n    c.set(0, r)",
        "contains": "c.push_back(r)\n    print(c.contains(r))",
        "insert": "c.insert(0, r)",
    },
    "Map": {
        "set": 'c["a"] = r',
        "insert": 'c.insert("a", r)',
        "get_or": 'c["b"] = c.get("z") else r',
        "get_or2": 'c["b"] = c.get_or("z", r)',
        "get_or_insert": 'c.get_or_insert("z", r)',
        "update": 'c["a"] = r\n    c["a"] = c["a"]',
        "lit": 'c = {"a": r}',
    },
    "Set": {
        "add": "c.add(r)",
        "insert": "c.insert(r)",
        "contains": "c.add(r)\n    print(c.contains(r))",
        "remove": "c.add(r)\n    print(c.remove(r))",
    },
    "MapK": {
        "set": "c[r] = 1",
        "get": 'c[r] = 1\n    print("{c.get(r)}")',
        "contains": "c[r] = 1\n    print(c.contains(r))",
        "remove": "c[r] = 1\n    c.remove(r)\n    print(c.len())",
    },
    "MapKR": {"get": 'c[1] = ref P(x: 4)\n    k := ref 1\n    print("{c.get(k)} {c.contains(k)} {c[k]}")'},
}


def references():
    for cont, ops in METHODS.items():
        for e, (t, a, b) in ELEMENTS.items():
            for o, code in ops.items():
                new = {
                    "List": f"List[{t}]()",
                    "Deque": f"Deque[{t}]()",
                    "Map": f"Map[str, {t}]()",
                    "Set": f"Set[{t}]()",
                    "MapK": f"Map[{t}, int]()",
                    "MapKR": "Map[int, ref P]()",
                }[cont]
                ch = "    r.x = 9\n" if "P" in e or e == "any" else ""
                if "i" in e and e != "any" and a.startswith("ref"):
                    ch = ""
                s = f"""struct P
    x int

impl T for P
    fn t(self) int
        self.x

trait T
    fn t(self) int

fn main()
    mut c := {new}
    mut r := {a}
    q := {b}
    {code}
    print(c.len())
{"" if e=="any" else "    print(c)"}
{ch}{"" if e=="any" else "    print(c)"}
    _ := q
"""
                yield f"ref_{cont}_{e}_{o}", s


VALUES = {
    "int": ("7", "7"),
    "str": ('"ab{1}"', "ab1"),
    "float": ("2.5", "2.5"),
    "u8": ("9.to_u8()", "9"),
    "bool": ("1 < 2", "true"),
    "S": ('S(a: 1, b: "q")', 'S(a: 1, b: "q")'),
    "E": ("E.B(n: 3)", "E.B(n: 3)"),
    "List[int]": ("[1, 2]", "[1, 2]"),
    "char": ("'x'", "x"),
    "Map[str, int]": ('{"k": 4}', '{"k": 4}'),
    "i32": ("5.to_i32()", "5"),
    "P": ("P(x: 1.5, y: 2.5)", "P(x: 1.5, y: 2.5)"),
}
PLACES = {  # name: (top, main); W = wanted type, V = value, K = plain type, show(x)
    "arg": ("fn f(x W) str\n    show(x)\n", '    v := V\n    print(f(v))\n    print(f(V))\n    print("{v}")'),
    "named": ("fn f(k int, x W) str\n    show(x)\n", "    print(f(x: V, k: 1))"),
    "ret": (
        "fn f(k int) W\n    if k == 1\n        return V\n    V\n",
        "    print(show(f(1)))\n    print(show(f(2)))",
    ),
    "retif": (
        "fn f(k int) W\n    if k == 1 then V else mk()\n",
        "    print(show(f(1)))\n    print(show(f(2)))",
    ),
    "field": (
        "struct H\n    k int\n    x W\n",
        "    mut h := H(k: 1, x: V)\n    print(show(h.x))\n    h.x = V\n    print(show(h.x))\n    g := h\n    h.x = mk()\n    print(show(g.x))",
    ),
    "list": (
        "",
        "    mut xs := [mk()]\n    xs.push(V)\n    xs.insert(0, V)\n    xs[1] = V\n    for x in xs\n        print(show(x))\n    print(xs.len())",
    ),
    "map": (
        "",
        '    mut m := {1: mk()}\n    m[2] = V\n    m[1] = V\n    for k, v in m\n        print("{k} {show(v)}")',
    ),
    "assign": (
        "",
        "    mut x := mk()\n    x = V\n    print(show(x))\n    y := x\n    x = V\n    print(show(y))",
    ),
    "chan": (
        "fn s(c Channel[W])\n    c.send(V)\n",
        '    c := Channel[W](2)\n    c.send(V)\n    t := spawn s(c)\n    t.wait() else e\n        print("bad")\n    for k in 0..2\n        if x := c.recv()\n            print(show(x))',
    ),
    "tuple": ("fn f() (int, W)\n    (1, V)\n", '    t := f()\n    print("{t.0} {show(t.1)}")'),
    "match": (
        "fn f(k int) W\n    match k\n        1 => V\n        _ => mk()\n",
        "    print(show(f(1)))\n    print(show(f(2)))",
    ),
    "res": (
        'fn f(k int) W ! Fail\n    if k == 3\n        return Fail(msg: "m")\n    V\n',
        "    print(show(f(1) else mk()))\n    print(show(f(3) else mk()))\n    x := f(1) else e\n        print(e)\n        return\n    print(show(x))",
    ),
    "spawn": ("fn f(x W) str\n    show(x)\n", '    t := spawn f(V)\n    print(t.wait() else "bad")'),
    "gen": ("fn f[T](a T, b T) T\n    b\n", "    print(show(f(mk(), V)))"),
    "box": (
        "struct Box[T]\n    v T\nfn Box.put(mut self, x T)\n    v = x\nfn Box.get(self) T\n    v\n",
        "    mut b := Box(v: mk())\n    b.put(V)\n    print(show(b.get()))\n    b.v = V\n    print(show(b.v))",
    ),
    "yield": ("fn f() Seq[W]\n    yield V\n    yield mk()\n", "    for x in f()\n        print(show(x))"),
    "deque": (
        "",
        "    mut d := Deque[W]()\n    d.push_back(V)\n    d.push_front(V)\n    d.set(0, V)\n    print(show(d[0]))\n    print(show(d[1]))",
    ),
    "mutparam": (
        "fn f(mut x W)\n    x = V\n",
        "    mut x := mk()\n    f(mut x)\n    print(show(x))\n    mut xs := [mk()]\n    f(mut xs[0])\n    print(show(xs[0]))",
    ),
    "method": ("struct Q\n    n int\nfn Q.f(self, x W) str\n    show(x)\n", "    print(Q(n: 1).f(V))"),
    "fnval": (
        "fn f(x W) str\n    show(x)\n",
        "    g := f\n    print(g(V))\n    h := |x W| show(x)\n    print(h(V))",
    ),
    "mutex": (
        "",
        "    m := Mutex(mk())\n    with m as mut x\n        x = V\n    with m as mut y\n        print(show(y))",
    ),
    "listlit": (
        'fn f(xs List[W]) str\n    [show(x) for x in xs].join(",")\n',
        "    print(f([V, V]))\n    print(f([mk(), V]))",
    ),
    "default": ("struct H\n    k int = 2\n    x W = V\n", "    print(show(H().x))"),
    "loop": ("", "    mut x := mk()\n    for i in 0..3\n        x = V\n        print(show(x))"),
}
TRAIT = """trait Tr
    fn txt(self) str

""" + "".join(
    f'impl Tr for {k}\n    fn txt(self) str\n        "{{self}}"\n\n'
    for k in VALUES
    if k not in ("u8", "i32", "char")
)
TYPES = (
    "struct S\n    a int\n    b str\n\nenum E\n    A\n    B(n int)\n\nstruct P\n    x float\n    y float\n\n"
)


def conversions():
    for k, (v, t) in VALUES.items():
        for w in (k + "?", "any Tr"):
            if w == "any Tr" and ("[" in k or k in ("u8", "i32", "char")):
                continue
            for n, (top, main) in PLACES.items():
                sh = (
                    "fn show(x W) str\n    "
                    + ('if v := x then "{v}" else "none"' if w != "any Tr" else "x.txt()")
                    + "\n"
                )
                s = TYPES + (
                    TRAIT.replace(
                        'impl Tr for List[int]\n    fn txt(self) str\n        "{self}"\n\n', ""
                    ).replace('impl Tr for Map[str, int]\n    fn txt(self) str\n        "{self}"\n\n', "")
                    if w == "any Tr"
                    else ""
                )
                b = (
                    (
                        sh
                        + "\nfn mk() W\n    V\n\n"
                        + top.replace("\nfn", "\n\nfn")
                        + "\nfn main()\n"
                        + main
                        + "\n"
                    )
                    .replace("W", w)
                    .replace("V", v)
                )
                kind = "".join(c for c in k if c.isalnum())
                yield f"conv_{n}_{kind}_{'any' if w=='any Tr' else 'opt'}", s + b


def main():
    where = sys.argv[1]
    os.makedirs(where, exist_ok=True)
    tables = {"errors": errors, "references": references, "conversions": conversions}
    for name in sys.argv[2:] or tables:
        n = 0
        for program, text in tables[name]():
            open(f"{where}/{program}.ail", "w").write(text)
            n += 1
        print(f"{name}: {n} programs")


if __name__ == "__main__":
    main()
