"""Writes one random program: each piece has its AIL text and what it does (machine.py).

What is in the programs: structs, enums, optionals, maps and lists inside each other, one shared `ref`, functions
with `mut` parameters, function literals kept in lists, struct fields and results, functions that fail in every way
(named errors, a union, text, `Fail`, an inferred error, `none`), `?` with and without a message, `else`,
`defer`, values with a `drop`, `match`, writes to elements and entries, loops with `break` and `continue` (also `for mut`),
and trait values.

Left out, because the language gives no single answer or another suite has it: overlapping `mut` arguments,
arithmetic that overflows, tasks, and files.
"""

import math
import re

from machine import (Absent, Block, Expr, Failure, Leave, LeaveLoop, Place, Slot, call, closure, one_turn, total)
from values import (BOOL, INT, OPEN, REF, STR, U8, WORDS, Cell, Types, closed, copy, is_open, list_of, own_type)

HEAD = """error enum Er
    Emp "empty"
    Bad(n u8) "bad n {n}"
    Txt(s str, l List[u8]) "txt {s}"

error struct Nb "nb {k}"
    k int

trait Tr
    fn val(self) int
    fn tag(self) str
        "<{val()}>"
    fn step(mut self, k int)
    fn chk(self, k int) u8 ! Er

unique struct Res
    n int

impl Drop for Res
    fn drop(mut self)
        print("drop {n}")

fn mk(n int) Res ! Nb
    if n % 2 != 0
        return Nb(k: n)
    Res(n: n)

"""

# How a function can fail, as its result type says it.
KINDS = {"named": " ! Er", "other": " ! Nb", "union": " ! Er | Nb", "text": " ! str", "fail": " ! Fail",
         "opt": "?", "inferred": "", None: ""}
# In which functions a `?` on a failure of this kind may stand (err.prop.*).
PASSES = {
    "named": ("named", "union", "inferred", "text"),
    "other": ("other", "union", "inferred", "text"),
    "union": ("union", "inferred", "text"),
    "text": ("text", "fail", "inferred"),
    "fail": ("fail", "text", "inferred"),
    "inferred": ("inferred", "text"),
    "opt": ("opt", "text", "fail", "inferred"),
}


def inside(e):
    """The text of `e` for `{..}` in a string: parentheses where it would start with a quote or a brace."""
    return f"({e.text})" if e.text[0] in '"{' or e.text.startswith("if ") else e.text


class NoValue(Exception):
    """No value of the type parameter is in reach here."""


class Scope:
    """The names in reach and what may stand here."""

    def __init__(self, outer=None, **changes):
        self.names = dict(outer.names) if outer else {}  # name -> (type, may be written)
        self.kind = outer.kind if outer else None  # how the function can fail
        self.gives_none = outer.gives_none if outer else False  # it returns an optional: `?` on `none` gives `none`
        self.functions = outer.functions if outer else 0  # how many of the program's functions are declared
        self.in_else = outer.in_else if outer else False  # inside a value that has an `else`
        self.no_try = outer.no_try if outer else False
        self.no_opt_try = outer.no_opt_try if outer else False
        self.in_loop = outer.in_loop if outer else False
        self.in_literal = outer.in_literal if outer else False
        self.labels = outer.labels if outer else []  # of the loops around this
        self.label = None  # of the loop whose body this is
        self.__dict__.update(changes)

    def literal(self, params, types):
        """The body of a function literal: what is outside can only be read (type.fn.5)."""
        names = {n: (t, False) for n, (t, _) in self.names.items()}
        names.update((p, (t, False)) for p, t in zip(params, types))
        return Scope(self, names=names, in_literal=True, no_try=True, kind=None, gives_none=False,
                     in_else=False, in_loop=False, labels=[])


class Function:
    def __init__(self, name, params, result, kind, body):
        self.name, self.params, self.result, self.kind, self.body = name, params, result, kind, body

    def takes_mut(self):
        return any(m for _, _, m in self.params)

    def is_method(self):
        return bool(self.params) and self.params[0][0] == "self"

    def gives(self, t):
        """Whether a call can give a `t`: its result is that type, or an open type that can be."""
        if not is_open(self.result):
            return self.result == t
        own = own_type(self.result, t)
        return own is not None and own[0] != "Opt" and not is_open(own) and closed(self.result, own) == t


class Program:
    def __init__(self, rng, functions, statements):
        self.rng, self.types = rng, Types(rng)
        self.functions, self.statements = functions, statements
        self.helpers, self.count, self.declared = {}, 0, []
        t = self.types
        own = t.declared
        self.used = [INT, INT, STR, BOOL, U8, list_of(INT), list_of(STR), list_of(U8), ("Map", INT),
                     ("Tup", INT, U8), *own, list_of(rng.choice(own)), ("Tup", STR, rng.choice(own))]
        self.fn_types = [("Fn", tuple(rng.choice(self.used) for _ in range(rng.choice([0, 0, 1, 1, 2]))),
                          rng.choice(self.used)) for _ in range(4)] + [("Fn", (), INT)]
        # A struct that holds a function value beside another value.
        t.structs.append([rng.choice(self.fn_types), rng.choice(self.used)])
        self.holder = ("Struct", len(t.structs) - 1)
        # The names of a method's own fields, which its parameters and locals may have too (trait.method.7).
        self.field_names = []
        self.traits = [u for u in own if u[0] == "Struct" and len(u) == 2][:3]
        self.methods = {}
        self.text = self.write()

    def chance(self, p):
        return self.rng.random() < p

    def new(self, prefix):
        if self.field_names and prefix in "aqvxwkb" and self.chance(0.3):
            return self.field_names.pop()
        self.count += 1
        return f"{prefix}{self.count}"

    # ---- places

    def places(self, scope, fits, writable=False):
        found = []
        for name, (type_, mutable) in scope.names.items():
            if writable and not mutable and type_ != REF:
                continue
            todo = [Place(name, type_, name, ())]
            while todo:
                p = todo.pop()
                if fits(p.type) and p.type != REF:
                    found.append(p)
                if len(p.path) >= 3:
                    continue
                under = self.types.shared if p.type == REF else p.type
                if under[0] in ("Struct", "Tup"):
                    for i, t in enumerate(self.types.fields(under)):
                        field = f"f{i}" if under[0] == "Struct" else str(i)
                        todo.append(Place(f"{p.text}.{field}", t, name, p.path + (i,)))
        return found

    def place(self, scope, type_, writable=False):
        fits = type_ if callable(type_) else lambda t: t == type_
        found = self.places(scope, fits, writable)
        return self.rng.choice(found) if found else None

    def printable(self, t):
        """Whether a value of type `t` has a text form: a function value has none."""
        if t[0] in ("Fn", "Ref") or t == self.holder or is_open(t):
            return False
        return all(self.printable(x) for x in t[1:]) if t[0] in ("List", "Map", "Opt", "Tup") else True

    # ---- values

    def same(self, t):
        """The name of a function that gives its argument back: it says the type of a literal."""
        return self.helper("same", t, f"(x {self.types.name(t)}) {self.types.name(t)}", ["x"])

    def helper(self, name, t, signature, body):
        key = (name, t)
        if key not in self.helpers:
            n = f"{name}{len(self.helpers)}"
            self.helpers[key] = (n, [f"fn {n}{'[T]' if is_open(t) else ''}{signature}"] + ["    " + x for x in body] + [""])
        return self.helpers[key][0]

    def literal(self, t, wanted, depth=2):
        """A literal; `wanted` when the place it goes to says its type."""
        if is_open(t):
            raise NoValue()
        text, value = self.constant(t, depth)
        if not wanted and not self.types.settled(t):
            text = f"{self.same(t)}({text})"
        return Expr(text, lambda f: copy(value))

    def constant(self, t, depth):
        rng, kind = self.rng, t[0]
        if kind in ("int", "u8"):
            n = rng.randint(0, 40 if kind == "int" else 9)
            return str(n), n
        if kind == "float":
            n = rng.randint(0, 9) + rng.choice([0.25, 0.5])
            return str(n), n
        if kind == "str":
            w = rng.choice(WORDS)
            return f'"{w}"', w
        if kind == "bool":
            b = self.chance(0.5)
            return ("true" if b else "false"), b
        if kind == "Opt":
            if depth < -3 or self.chance(0.3):
                return "none", None
            text, value = self.constant(t[1], depth - 1)
            # A bare number is no `u8?` where a parameter wants one.
            return (f"{text}.to_u8()" if t[1] == U8 else text), value
        if kind == "List":
            items = [self.constant(t[1], depth - 1) for _ in range(rng.randint(1, 3) if depth > -2 else 0)]
            if not items:
                return f"List[{self.types.name(t[1])}]()", []
            return "[" + ", ".join(x for x, _ in items) + "]", [v for _, v in items]
        if kind == "Map":
            keys = rng.sample(["a", "b", "k"], rng.randint(1, 2))
            items = [self.constant(t[1], depth - 1) for _ in keys]
            text = "{" + ", ".join(f'"{k}": {x}' for k, (x, _) in zip(keys, items)) + "}"
            return text, {k: v for k, (_, v) in zip(keys, items)}
        text, variant, types = self.maker(t)
        items = [self.constant(u, depth - 1) for u in types]
        return self.joined(text, t, [x for x, _ in items]), variant + [v for _, v in items]

    def maker(self, t):
        """How a struct, tuple or enum value starts, what it holds first, and the types of its parts."""
        if t[0] == "Enum":
            j = self.rng.randrange(len(self.types.enums[t[1]]))
            return f"{self.start_of(t, j)}.C{j}", [j], self.types.variants(t)[j]
        return ("" if t[0] == "Tup" else self.start_of(t, 0)), [], self.types.fields(t)

    def start_of(self, t, j):
        """The name of a struct or enum before its fields: a generic one may leave out a type that a field tells."""
        if len(t) == 3:
            fields = self.types.enums[t[1]][j] if t[0] == "Enum" else self.types.structs[t[1]]
            if OPEN in fields and self.types.settled(t[2]) and self.chance(0.5):
                return f"{t[0][0]}{t[1]}"
        return self.types.name(t)

    def joined(self, start, t, parts):
        if t[0] != "Tup":
            parts = [f"f{i}: {x}" for i, x in enumerate(parts)]
        return f"{start}({', '.join(parts)})" if parts else start

    def open_value(self, scope, t):
        """The simplest value of a type with the type parameter in it."""
        p = self.place(scope, t)
        if p:
            return Expr(p.text, p.read)
        if t == OPEN:
            raise NoValue()
        if t[0] == "Opt":
            inner = self.open_value(scope, t[1])
            return Expr(f"{self.same(t)}({inner.text})", inner.value)
        if t[0] == "List":
            return Expr(f"{self.types.name(t)}()", lambda f: [])
        if t[0] == "Map":
            return Expr(f"{self.types.name(t)}()", lambda f: {})
        if t[0] in ("Struct", "Enum"):
            return self.parts(scope, t, 0)
        items = [self.value(scope, u, 0) for u in t[1:]]
        return Expr(f"({', '.join(x.text for x in items)})", lambda f: [x.value(f) for x in items])

    def value(self, scope, t, depth, wanted=False):
        """A random expression of type `t`."""
        if t[0] == "Fn":
            return self.function_value(scope, t, depth, wanted)
        if t[0] == "List" and t[1][0] == "Fn":
            return self.function_list(scope, t, depth, wanted)
        p = self.place(scope, t)
        if p and self.rng.random() < (0.8 if depth <= 0 else 0.3):
            return Expr(p.text, p.read)
        if depth <= 0:
            return self.simplest(scope, t, depth, wanted)
        ways = [self.plain_call, self.tried, self.tried, self.with_else, self.chosen, self.called_value, self.applied,
                self.by_type, self.by_type, self.by_type]
        for _ in range(4):
            e = self.rng.choice(ways)(scope, t, depth, wanted)
            if e:
                return e
        return self.simplest(scope, t, depth, wanted)

    def simplest(self, scope, t, depth, wanted):
        if t == self.holder:
            return self.parts(scope, t, depth)
        return self.open_value(scope, t) if is_open(t) else self.literal(t, wanted)

    def parts(self, scope, t, depth):
        """A struct, tuple or enum made of random values."""
        start, variant, types = self.maker(t)
        items = [self.value(scope, u, depth - 1, True) for u in types]
        text = self.joined(start, t, [x.text for x in items])
        return Expr(text, lambda f: variant + [x.value(f) for x in items])

    def plain_call(self, scope, t, depth, wanted):
        """A call of a function that cannot fail."""
        found = [g for g in self.declared[: scope.functions]
                 if g.gives(t) and not g.kind and not (scope.in_literal and g.takes_mut())]
        return self.call_of(scope, self.rng.choice(found), depth, t) if found else None

    def call_of(self, scope, g, depth, result=None):
        """`g(..)`: its arguments are worked out from left to right, a `mut` one is the place itself. `result` is the
        type wanted from a generic function."""
        args = []
        own = own_type(g.result, result) if result and is_open(g.result) else None
        if own and not self.printable(own):
            return None
        # A place in the shared object can be `mut` only where `g` can't reach that object by itself.
        alone = not any(u == REF or u == self.holder or not self.printable(closed(u, own or INT)) for _, u, _ in g.params)
        for _, t, mutable in g.params:
            generic = is_open(t)
            if generic:
                if not own:
                    return None
                t = closed(t, own)
            if mutable:
                found = [p for p in self.places(scope, lambda u: u == t, True)
                         if alone or scope.names[p.name][0] != REF]
                if not found:
                    return None
                p = self.rng.choice(found)
                args.append(Expr("mut " + p.text, lambda f, p=p: Slot(p, f)))
            elif t == REF:
                name = next((n for n, (u, _) in scope.names.items() if u == REF), None)
                if not name:
                    return None
                args.append(Expr(name, lambda f, n=name: f.names[n]))
            else:
                # `x?.m() else y` is common in programs and rare by chance.
                tries = not args and scope.in_else and t[0] != "Fn" and self.chance(0.4)
                e = self.tried(scope, t, depth - 1, False) if tries else None
                args.append(e or self.value(scope, t, depth - 1, not generic))
        names = [n for n, _, _ in g.params]
        texts = [a.text for a in args]
        if g.is_method():
            head = f"{texts.pop(0).removeprefix('mut ')}.{g.name.split('.')[1]}"
        else:
            head = g.name
        return Expr(f"{head}({', '.join(texts)})",
                    lambda f: call(f.world, names, [a.value(f) for a in args], g.body))

    def may_fail(self, scope, t, depth, allowed=lambda kind: True):
        """Something that may give no `t`, and how: a call, an element that may not be there, an optional."""
        found = [g for g in self.declared[: scope.functions]
                 if g.gives(t) and g.kind and not g.takes_mut() and allowed(g.kind)]
        if found and self.chance(0.75):
            g = self.rng.choice(found)
            e = self.call_of(scope, g, depth, t)
            if e:
                return e, g.kind
        if not allowed("opt") or t[0] == "Opt":
            return None
        p = self.place(scope, list_of(t))
        if p:
            i = self.value(scope, INT, 0)

            def element(f):
                items = p.live(f)
                n = i.value(f)
                return copy(items[n]) if 0 <= n < len(items) else None

            return Expr(f"{p.text}.get({i.text})", element), "opt"
        if self.printable(t) and self.chance(0.4):
            xs, at = self.value(scope, list_of(t), min(depth, 1) - 1), self.rng.choice([0, -1])

            def end(f):
                items = xs.value(f)
                return items[at] if items else None

            return Expr(f"{xs.text}.{'first' if at == 0 else 'last'}()", end), "opt"
        p = self.place(scope, ("Map", t))
        if p:
            k = self.rng.choice("abk")
            return Expr(f'{p.text}.get("{k}")', lambda f: copy(p.live(f).get(k))), "opt"
        p = self.place(scope, ("Opt", t))
        if p:
            return Expr(p.text, p.read), "opt"
        if t == INT:
            s = self.value(scope, STR, 0)

            def number(f):
                text = s.value(f)
                return int(text) if re.fullmatch("-?[0-9]+", text) else None

            return Expr(f"{s.text}.to_int()", number), "opt"
        return None

    def tried(self, scope, t, depth, wanted):
        """`x?`, with or without a message."""
        if scope.no_try:
            return None

        def allowed(kind):
            if kind == "opt" and (scope.no_opt_try or scope.in_else):
                return not scope.no_opt_try
            return scope.kind in PASSES[kind]

        found = self.may_fail(scope, t, depth, allowed)
        if not found:
            return None
        e, kind = found
        here = scope.kind
        if kind != "opt":
            message = self.message(scope, depth) if self.chance(0.25) else None

            def passed(f):
                try:
                    return e.value(f)
                except Failure as failure:
                    if message:
                        message.value(f)
                    raise Leave(self.converted(failure, here)) from None

            return Expr(f"({e.text}? {message.text})" if message else f"{e.text}?", passed)
        message = None
        if not (scope.in_else or scope.gives_none) and here in ("text", "fail", "inferred") and self.chance(0.4):
            message = self.message(scope, depth)
        to_else = scope.in_else

        def present(f):
            v = e.value(f)
            if v is not None:
                return v
            if to_else:
                raise Absent()
            if here == "opt" or scope.gives_none:
                raise Leave(None)
            text = message.value(f) if message else "a value is absent"
            raise Leave(Failure(here, text if here != "inferred" else "a value is absent"))

        return Expr(f"({e.text}? {message.text})" if message else f"{e.text}?", present)

    def converted(self, failure, kind):
        """The failure as a function of this kind gives it on (err.prop.6, err.fail.*)."""
        if kind == "text" or kind == "fail" and failure.name != "fail":
            return Failure(kind, failure.text)
        return failure

    def message(self, scope, depth):
        n = self.value(Scope(scope, no_try=True), INT, min(depth, 1))
        word = self.rng.choice(["ctx", "at", "no value"])
        return Expr(f'"{word} {{{inside(n)}}}"', lambda f: f"{word} {n.value(f)}")

    def with_else(self, scope, t, depth, wanted):
        if t[0] == "Opt" or t == self.holder:
            return None
        found = self.may_fail(Scope(scope, in_else=True, no_opt_try=False), t, depth)
        if not found:
            return None
        e, _ = found
        other = self.value(scope, t, depth - 1, wanted)

        def either(f):
            try:
                v = e.value(f)
            except (Failure, Absent):
                v = None
            return other.value(f) if v is None else v

        return Expr(f"({e.text} else {other.text})", either)

    def chosen(self, scope, t, depth, wanted):
        test = self.value(scope, BOOL, depth - 1)
        a, b = self.value(scope, t, depth - 1, wanted), self.value(scope, t, depth - 1, wanted)
        return Expr(f"(if {test.text} then {a.text} else {b.text})",
                    lambda f: a.value(f) if test.value(f) else b.value(f))

    # ---- function values

    def function_value(self, scope, t, depth, wanted):
        p = self.place(scope, t)
        if p and self.chance(0.4):
            return Expr(p.text, p.live)
        p = self.place(scope, list_of(t))
        if p and self.chance(0.3):
            return Expr(f"{p.text}[0]", lambda f: p.live(f)[0])
        if not t[1] and self.chance(0.5):
            # A function that gives a literal which keeps its parameter.
            of = self.types.name(t[2])
            name = self.helper("keep", t[2], f"(p {of}) fn() {of}", ["|| p"])
            x = self.value(scope, t[2], depth - 1, True)

            def kept(f):
                v = copy(x.value(f))
                return lambda: copy(v)

            return Expr(f"{name}({x.text})", kept)
        if t == ("Fn", (), INT) and self.chance(0.7):
            w = self.writer_call(scope)
            if w:
                return self.closed(scope, [], w, "|| ")
        params = [self.new("a") for _ in t[1]]
        body = self.value(scope.literal(params, t[1]), t[2], depth - 1, wanted)
        if wanted:
            head = "|" + ", ".join(params) + "| "
        else:
            head = "|" + ", ".join(f"{p} {self.types.name(u)}" for p, u in zip(params, t[1])) + "| "
        return self.closed(scope, params, body, head if params else "|| ")

    def closed(self, scope, params, body, head):
        names = [n for n in scope.names if re.search(rf"\b{n}\b", body.text)]
        return Expr(head + body.text, lambda f: closure(f, names, params, body))

    def function_list(self, scope, t, depth, wanted):
        p = self.place(scope, t)
        if p and self.chance(0.4):
            return Expr(p.text, p.read)
        items = [self.function_value(scope, t[1], depth - 1, True) for _ in range(self.rng.randint(1, 3))]
        return Expr(f"{self.same(t)}([{', '.join(x.text for x in items)}])", lambda f: [x.value(f) for x in items])

    def called_value(self, scope, t, depth, wanted):
        """A call of a function value that a local, a field or a list holds."""
        fits = [u for u in self.fn_types if u[2] == t]
        p = self.place(scope, lambda u: u in fits)
        if not p:
            return None
        args = [self.value(scope, u, depth - 1, True) for u in p.type[1]]
        head = f"({p.text})" if p.path else p.text

        def result(f):
            g = p.live(f)
            return g(*[a.value(f) for a in args])

        return Expr(f"{head}({', '.join(a.text for a in args)})", result)

    def applied(self, scope, t, depth, wanted):
        """A call of a small function that takes a function value."""
        if t == self.holder:
            return None
        of, way = self.types.name(t), self.rng.choice(["apply", "after", "twice"])
        if way == "apply":
            name = self.helper(way, t, f"(f fn() {of}) {of}", ["f()"])
            g = self.function_value(scope, ("Fn", (), t), depth, True)
            return Expr(f"{name}({g.text})", lambda f: g.value(f)())
        x = self.value(scope, t, depth - 1, True)
        if way == "after":
            # `p` keeps its value while `f` changes what it came from (own.val.1).
            name = self.helper(way, t, f"(p {of}, f fn() int) {of}", ["_ := f()", "p"])
            g = self.function_value(scope, ("Fn", (), INT), depth, True)

            def after(f):
                v = x.value(f)
                g.value(f)()
                return v

            return Expr(f"{name}({x.text}, {g.text})", after)
        name = self.helper(way, t, f"(p {of}, f fn({of}) {of}) {of}", ["f(f(p))"])
        param = self.new("a")
        body = self.value(scope.literal([param], [t]), t, depth - 1, True)
        g = self.closed(scope, [param], body, f"|{param}| ")

        def twice(f):
            v = x.value(f)
            h = g.value(f)
            return h(h(v))

        return Expr(f"{name}({x.text}, {g.text})", twice)

    def writer_call(self, scope):
        """A call that changes the shared object and gives an int."""
        name = next((n for n, (t, _) in scope.names.items() if t == REF), None)
        writers = [g for g in self.declared[: scope.functions] if g.name[0] == "w"]
        if not name or not writers:
            return None
        g = self.rng.choice(writers)
        return Expr(f"{g.name}({name})", lambda f: call(f.world, ["c"], [f.names[name]], g.body))

    # ---- values by type

    def by_type(self, scope, t, depth, wanted):
        if t == self.holder:
            return self.parts(scope, t, depth)
        make = {"int": self.int_value, "bool": self.bool_value, "str": self.str_value, "List": self.list_value,
                "Struct": lambda *a: self.parts(scope, t, depth), "Enum": lambda *a: self.parts(scope, t, depth)}
        if t[0] in make:
            return make[t[0]](scope, t, depth, wanted)
        if t[0] == "Tup" and (wanted or self.types.settled(t)):
            return self.parts(scope, t, depth)
        return None

    def literal_over(self, scope, types, result, depth, wanted):
        """A function literal passed to a collection's method."""
        params = [self.new("a") for _ in types]
        body = self.value(scope.literal(params, types), result, depth - 1, wanted)
        return self.closed(scope, params, body, "|" + ", ".join(params) + "| ")

    def int_value(self, scope, t, depth, wanted):
        rng, r = self.rng, self.rng.random()
        if r < 0.2:
            w = self.writer_call(scope)
            if w:
                return w
        if r < 0.35:
            p = self.place(scope, lambda u: u[0] in ("List", "Map"))
            if p:
                return Expr(f"{p.text}.len()", lambda f: len(p.live(f)))
        if r < 0.5:
            xs = self.value(scope, list_of(INT), depth - 1)
            g = self.literal_over(scope, [INT, INT], INT, depth, False)

            def folded(f):
                items, h, total = xs.value(f), g.value(f), 0
                for x in items:
                    total = h(total, x)
                return total

            return Expr(f"{xs.text}.fold(0, {g.text})", folded)
        if r < 0.6:
            p = self.place(scope, lambda u: u in self.traits)
            if p:
                return Expr(f"{p.text}.val()", lambda f: self.method(f, p.read(f), p.type, "val"))
        a, b, op = self.value(scope, INT, depth - 1), self.value(scope, INT, depth - 1), rng.choice("+-")

        def reckoned(f):
            x = a.value(f)
            y = b.value(f)
            return int(math.fmod(x + y if op == "+" else x - y, 1000))

        return Expr(f"(({a.text} {op} {b.text}) % 1000)", reckoned)

    def bool_value(self, scope, t, depth, wanted):
        r = self.rng.random()
        if r < 0.3:
            xs = self.value(scope, list_of(INT), depth - 1)
            g, name = self.literal_over(scope, [INT], BOOL, depth, False), self.rng.choice(["any", "all"])

            def found(f):
                items, h = xs.value(f), g.value(f)
                return any(map(h, items)) if name == "any" else all(map(h, items))

            return Expr(f"{xs.text}.{name}({g.text})", found)
        if r < 0.45:
            t = self.rng.choice([u for u in self.used if self.types.settled(u) and not is_open(u)])
            if self.chance(0.6):
                a, b = self.value(scope, t, depth - 1), self.value(scope, t, depth - 1)

                def same(f):
                    x = a.value(f)
                    return x == b.value(f)

                return Expr(f"({a.text} == {b.text})", same)
            xs, x = self.value(scope, list_of(t), depth - 1), self.value(scope, t, depth - 1)

            def holds(f):
                items = xs.value(f)
                return x.value(f) in items

            return Expr(f"{xs.text}.contains({x.text})", holds)
        if r < 0.6:
            a, b, op = self.value(scope, BOOL, depth - 1), self.value(scope, BOOL, depth - 1), self.rng.choice(["and", "or"])
            if op == "and":
                return Expr(f"({a.text} and {b.text})", lambda f: a.value(f) and b.value(f))
            return Expr(f"({a.text} or {b.text})", lambda f: a.value(f) or b.value(f))
        a, b, op = self.value(scope, INT, depth - 1), self.value(scope, INT, depth - 1), self.rng.choice(["<", ">=", "=="])

        def compared(f):
            x = a.value(f)
            y = b.value(f)
            return x < y if op == "<" else x >= y if op == ">=" else x == y

        return Expr(f"({a.text} {op} {b.text})", compared)

    def str_value(self, scope, t, depth, wanted):
        if self.chance(0.6):
            p = self.place(scope, lambda u: u != STR and self.printable(u))
            if p:
                return Expr(f'"<{{{p.text}}}>"', lambda f: "<" + self.types.text(p.live(f), p.type) + ">")
        a, b = self.value(scope, INT, depth - 1), self.value(scope, STR, depth - 1)

        def cut(f):
            x = a.value(f)
            return (str(x) + b.value(f))[:1]

        return Expr(f'"{{{inside(a)}}}{{{inside(b)}}}".slice(0, 1)', cut)

    def list_value(self, scope, t, depth, wanted):
        rng, r, item = self.rng, self.rng.random(), t[1]
        if self.chance(0.3):
            return self.part_of_list(scope, t, depth)
        source = rng.choice([INT, STR, rng.choice(self.used)])
        if r < 0.3 and self.types.settled(item):
            xs = self.value(scope, list_of(source), depth - 1)
            g = self.literal_over(scope, [source], item, depth, False)

            def mapped(f):
                items = xs.value(f)
                h = g.value(f)
                return [h(copy(x)) for x in items]

            return Expr(f"{xs.text}.map({g.text})", mapped)
        if r < 0.45:
            xs, g = self.value(scope, t, depth - 1), self.literal_over(scope, [item], BOOL, depth, False)

            def kept(f):
                items = xs.value(f)
                h = g.value(f)
                return [x for x in items if h(copy(x))]

            return Expr(f"{xs.text}.filter({g.text})", kept)
        if r < 0.55 and self.types.settled(item):
            xs = self.value(scope, list_of(source), depth - 1)
            g = self.literal_over(scope, [source], t, depth, False)

            def flat(f):
                items = xs.value(f)
                h = g.value(f)
                return [y for x in items for y in h(copy(x))]

            return Expr(f"{xs.text}.flat_map({g.text})", flat)
        if r < 0.7:
            xs, g = self.value(scope, t, depth - 1), self.literal_over(scope, [item], INT, depth, False)

            def ordered(f):
                items = xs.value(f)
                h = g.value(f)
                keys = [h(copy(x)) for x in items]
                return [items[i] for i in sorted(range(len(items)), key=keys.__getitem__)]

            return Expr(f"{xs.text}.sorted(by: {g.text})", ordered)
        if not wanted and not self.types.settled(item):
            return None
        items = [self.value(scope, item, depth - 1, wanted) for _ in range(rng.randint(1, 2))]
        return Expr("[" + ", ".join(x.text for x in items) + "]", lambda f: [x.value(f) for x in items])

    def part_of_list(self, scope, t, depth):
        """Lists made of other lists: a slice, both ends turned, two joined, the values of a map, a comprehension."""
        way = self.rng.choice(["take", "slice", "reversed", "concat", "values", "comprehension", "comprehension"])
        if way == "values":
            p = self.place(scope, ("Map", t[1]))
            if p:
                return Expr(f"{p.text}.values()", lambda f: copy(list(p.live(f).values())))
        if way == "comprehension" and self.types.settled(t[1]):
            source = self.rng.choice(self.used)
            xs, name = self.value(scope, list_of(source), depth - 1), self.new("x")
            inner = Scope(scope, no_try=True)
            inner.names[name] = (source, False)
            e, test = self.value(inner, t[1], depth - 1), self.value(inner, BOOL, 1)

            def made(f):
                out = []
                for x in xs.value(f):
                    f.world.tick()
                    f.names[name] = x
                    if test.value(f):
                        out.append(copy(e.value(f)))
                return out

            return Expr(f"[{e.text} for {name} in {xs.text} if {test.text}]", made)
        xs = self.value(scope, t, depth - 1)
        if way == "take":
            n = self.rng.randint(0, 3)
            return Expr(f"{xs.text}.take({n})", lambda f: xs.value(f)[:n])
        if way == "concat":
            ys = self.value(scope, t, depth - 1)

            def joined(f):
                items = xs.value(f)
                return items + ys.value(f)

            return Expr(f"{xs.text}.concat({ys.text})", joined)
        if way == "slice":
            p = self.place(scope, t)
            if p:
                return Expr(f"{p.text}[{p.text}.len() / 2..]", lambda f: p.read(f)[len(p.live(f)) // 2:])
        return Expr(f"{xs.text}.reversed()", lambda f: xs.value(f)[::-1])

    # ---- statements

    def failing(self, scope, depth=1):
        """`return E(..)` as a function of this kind writes it."""
        kind, inner = scope.kind, Scope(scope)
        if kind == "opt":
            def leave(f):
                raise Leave(None)

            return "return none", leave
        if kind in ("text", "fail"):
            n = self.value(inner, INT, depth)
            word = "bad" if kind == "text" else "fail"
            text = f'"{word} {{{inside(n)}}}"'

            def leave(f):
                raise Leave(Failure(kind, f"{word} {n.value(f)}"))

            return (f"return {text}" if kind == "text" else f"return Fail(msg: {text})"), leave
        dot = "Er." if kind in ("union", "inferred") else self.rng.choice(["", "Er."])
        name = {"named": "Er", "other": "Nb"}.get(kind) or self.rng.choice(["Er", "Nb"])
        if name == "Nb":
            n = self.value(inner, INT, depth, True)

            def leave(f):
                v = n.value(f)
                raise Leave(Failure("Nb", f"nb {v}", v))

            return f"return Nb(k: {n.text})", leave
        variant = self.rng.choice(["Emp", "Bad", "Txt"])
        if variant == "Emp":
            def leave(f):
                raise Leave(Failure("Emp", "empty"))

            return f"return {dot}Emp", leave
        if variant == "Bad":
            n = self.value(inner, U8, depth, True)

            def leave(f):
                v = n.value(f)
                raise Leave(Failure("Bad", f"bad n {v}", v))

            return f"return {dot}Bad(n: {n.text})", leave
        s, xs = self.value(inner, STR, depth, True), self.value(inner, list_of(U8), depth, True)

        def leave(f):
            v = s.value(f)
            items = xs.value(f)
            raise Leave(Failure("Txt", f"txt {v}", v, items))

        return f"return {dot}Txt(s: {s.text}, l: {xs.text})", leave

    def leave(self, scope, block):
        """A way out of the block: `break`, `continue` or a failure. False when there is none."""
        if scope.in_loop and self.chance(0.4):
            ends = self.chance(0.5)
            label = self.rng.choice(scope.labels) if scope.labels and self.chance(0.6) else None

            def out(f):
                raise LeaveLoop(ends, label)

            block.add(("break" if ends else "continue") + (f" {label}" if label else ""), out)
            return True
        if not scope.kind:
            return False
        block.add(*self.failing(scope))
        return True

    def show(self, block, e, t):
        if not self.printable(t):
            block.add('print("[..]")', lambda f: f.print("[..]"))
            return
        block.add(f'print("[{{{inside(e)}}}]")', lambda f: f.print("[" + self.types.text(e.value(f), t) + "]"))

    def show_error(self, block, kind, name):
        """Print the error that the frame keeps under `name`, by its variants or by its text."""
        if kind in ("named", "union") and self.chance(0.65):
            dot = "Er." if kind == "union" else ""
            block.add(f"match {name}", None)
            if kind == "union":
                block.add(f'    Nb => print("is nb {{{name}.k}}")', None)
            block.add(f'    {dot}Emp => print("is empty")', None)
            block.add(f'    {dot}Bad(n) => print("is bad {{n}}")', None)

            def by_variant(f):
                e = f.names[name]
                known = {"Emp": "is empty", "Nb": "is nb {0}", "Bad": "is bad {0}", "Txt": "is text {0} {1}"}
                f.print(known[e.name].format(*e.values))

            block.add(f'    {dot}Txt(s, l) => print("is text {{s}} {{l}}")', by_variant)
            return
        block.add(f'print("err {{{name}}}")', lambda f: f.print("err " + f.names[name].text))

    def statements_in(self, scope, block, n, depth):
        """Up to `n` random statements; what they declare stays in `scope`."""
        ways = [self.declare] * 4 + [self.declare_failing] * 4 + [self.assign] * 3 + [self.push] * 2 + [self.loop] * 2 + [
            self.change_element, self.change_element, self.set_entry, self.remove_entry, self.add_to, self.matched,
            self.change_all, self.over_map, self.list_method, self.list_method, self.taken_apart, self.if_present, self.branch, self.give_up, self.exit_action, self.exit_action, self.trait_values, self.write_shared, self.by_blocks,
            self.print_value, self.declare_function, self.declare_function, self.local_function]
        for _ in range(n):
            try:
                self.rng.choice(ways)(scope, block, depth)
            except NoValue:
                continue

    def body(self, scope, n, depth):
        block = Block()
        self.statements_in(scope, block, n, depth)
        if not block.lines:
            block.add('print("-")', lambda f: f.print("-"))
        return block

    def bind(self, scope, block, name, e, t, mutable):
        def step(f):
            f.names[name] = copy(e.value(f))

        block.add(f"{'mut ' if mutable else ''}{name} := {e.text}", step)
        scope.names[name] = (t, mutable)

    def declare(self, scope, block, depth):
        t, name = self.rng.choice(self.used), self.new("v")
        self.bind(scope, block, name, self.value(scope, t, 2), t, self.chance(0.6))
        if self.chance(0.4):
            self.show(block, Place(name, t, name, ()).as_expr(), t)

    def declare_function(self, scope, block, depth):
        r = self.rng.random()
        t = self.rng.choice(self.fn_types)
        if r < 0.3:
            t = list_of(t)
        elif r < 0.5:
            t = self.holder
        name = self.new("g")
        self.bind(scope, block, name, self.value(scope, t, 3), t, True)

    def local_function(self, scope, block, depth):
        if depth < 2:
            return
        t = self.rng.choice(self.fn_types)
        params, name = [self.new("q") for _ in t[1]], self.new("lf")
        inner = scope.literal(params, t[1])
        body = Block()
        self.statements_in(inner, body, 2, 1)
        body.result = self.value(inner, t[2], 2, True)
        body.lines.append(body.result.text)
        names = [n for n in scope.names if any(re.search(rf"\b{n}\b", x) for x in body.lines)]
        head = ", ".join(f"{p} {self.types.name(u)}" for p, u in zip(params, t[1]))

        def step(f):
            f.names[name] = closure(f, names, params, body)

        block.add_block(f"fn {name}({head}) {self.types.name(t[2])}", body, step)
        scope.names[name] = (t, False)

    def declare_failing(self, scope, block, depth):
        """`v := f() else e` with a block, or `if v := f()`."""
        found = [g for g in self.declared[: scope.functions]
                 if g.kind and not is_open(g.result) and not (scope.in_literal and g.takes_mut())]
        if not found:
            return
        g = self.rng.choice(found)
        e = self.call_of(Scope(scope, no_opt_try=True), g, 2)
        if not e:
            return
        name, error, other = self.new("v"), self.new("er"), Block()
        said = "" if g.kind == "opt" else " " + error
        if said:
            self.show_error(other, g.kind, error)
        else:
            other.add('print("absent")', lambda f: f.print("absent"))

        def got(f):
            try:
                v = e.value(f)
            except Failure as failure:
                f.names[error] = failure
                return False
            f.names[name] = v
            return v is not None

        if self.chance(0.55):
            if self.chance(0.5) or not self.leave(Scope(scope), other):
                other.result = self.value(scope, g.result, 1)
                other.lines.append(other.result.text)

            def step(f):
                if not got(f):
                    f.names[name] = other.run(f)

            mutable = self.chance(0.4)
            block.add_block(f"{'mut ' if mutable else ''}{name} := {e.text} else{said}", other, step)
            scope.names[name] = (g.result, mutable)
            return
        yes = Scope(scope)
        yes.names[name] = (g.result, False)
        then = Block()
        if self.printable(g.result):
            self.show(then, Place(name, g.result, name, ()).as_expr(), g.result)
        self.statements_in(yes, then, 1, depth - 1)
        if not then.lines:
            then.add('print("got")', lambda f: f.print("got"))
        self.statements_in(Scope(scope), other, 1, depth - 1)
        self.two_ways(block, f"if {name} := {e.text}", got, then, f"else{said}", other)

    def two_ways(self, block, head, test, then, middle, other):
        block.lines.append(head)
        block.lines += ["    " + x for x in then.lines]
        if other:
            block.lines.append(middle)
            block.lines += ["    " + x for x in other.lines]

        def step(f):
            if test(f):
                then.run(f)
            elif other:
                other.run(f)

        block.steps.append(step)

    def assign(self, scope, block, depth):
        p = self.place(scope, lambda t: t != REF, True)
        if p:
            e = self.value(scope, p.type, 2, True)
            block.add(f"{p.text} = {e.text}", lambda f: p.write(f, copy(e.value(f))))

    def push(self, scope, block, depth):
        p = self.place(scope, lambda t: t[0] == "List", True)
        if p:
            e = self.value(scope, p.type[1], 2, True)

            def step(f):
                v = copy(e.value(f))
                p.live(f).append(v)

            block.add(f"{p.text}.push({e.text})", step)

    def list_method(self, scope, block, depth):
        """A method that changes a list where it is: in a local, the shared object, a field or an element."""
        guard, p = None, self.place(scope, lambda t: t[0] == "List" and t[1][0] != "Fn", True)
        if self.chance(0.4):
            for _ in range(8):
                found = self.element(scope)
                if found and found[2].type[0] == "List":
                    guard, p = found[:2], found[2]
                    break
        if not p:
            return
        # Values are made before the guard and the length test: they may change the list.
        t, inner, outer = p.type[1], Block(), Scope(scope)

        def value(u):
            name = self.new("x")
            self.bind(outer, block, name, self.value(scope, u, 2), u, False)
            return Place(name, u, name, ())

        def change(text, action):
            inner.add(f"{p.text}.{text}", lambda f: action(p.live(f), f))

        way = self.rng.choice(["insert", "extend", "itself", "reverse", "clear", "pop", "sort", "sort", "swap", "remove_at"])
        size = 0
        if way == "insert":
            x = value(t)
            change(f"insert(0, {x.text})", lambda items, f: items.insert(0, x.read(f)))
        elif way == "extend":
            xs = value(p.type)
            change(f"extend({xs.text})", lambda items, f: items.extend(xs.read(f)))
        elif way == "itself":
            size = 1
            change(f"extend({p.text}[1..])", lambda items, f: items.extend(copy(items[1:])))
        elif way == "sort" and t in (INT, STR, U8) and self.chance(0.5):
            change("sort()", lambda items, f: items.sort())
        elif way == "sort":
            # The key reads nothing outside: what it may do to a list that is being sorted is not defined.
            g = self.literal_over(Scope(functions=0, no_try=True), [t], INT, 1, False)

            def ordered(items, f):
                key = g.value(f)
                items.sort(key=lambda x: key(copy(x)))

            change(f"sort(by: {g.text})", ordered)
        elif way == "swap":
            size = 2

            def swapped(items, f):
                items[0], items[1] = items[1], items[0]

            change("swap(0, 1)", swapped)
        elif way == "remove_at":
            size = 1
            inner.add(f"_ := {p.text}.remove_at(0)", lambda f: p.live(f).pop(0))
        elif way == "pop":
            inner.add(f"_ := {p.text}.pop()", lambda f: p.live(f) and p.live(f).pop())
        else:
            change(f"{way}()", lambda items, f: getattr(items, way)())
        if size:
            sized = Block()
            self.two_ways(sized, f"if {p.text}.len() >= {size}", lambda f: len(p.live(f)) >= size, inner, "", None)
            inner = sized
        if guard:
            self.two_ways(block, guard[0], guard[1], inner, "", None)
        else:
            block.lines += inner.lines
            block.steps += inner.steps

    def taken_apart(self, scope, block, depth):
        """`a, b := e`"""
        t = self.rng.choice([u for u in self.used if u[0] == "Tup"])
        e, names = self.value(scope, t, 2), [self.new("v") for _ in t[1:]]

        def step(f):
            f.names.update(zip(names, copy(e.value(f))))

        block.add(f"{', '.join(names)} := {e.text}", step)
        for name, u in zip(names, t[1:]):
            scope.names[name] = (u, False)

    def if_present(self, scope, block, depth):
        """`if x := p`: `x` keeps its value while the block changes `p`."""
        p = self.place(scope, lambda t: t[0] == "Opt")
        if not p or depth <= 0:
            return
        name, inner = self.new("v"), Scope(scope)
        inner.names[name] = (p.type[1], False)
        then = self.body(inner, 2, depth - 1)
        self.show(then, Expr(name, lambda f: f.names[name]), p.type[1])

        def test(f):
            f.names[name] = p.read(f)
            return f.names[name] is not None

        self.two_ways(block, f"if {name} := {p.text}", test, then, "", None)

    def add_to(self, scope, block, depth):
        """`p += e`: the old value is read first, and the sum goes to what the place is after `e`."""
        p = self.place(scope, INT, True)
        if p:
            e = self.value(scope, INT, 2, True)

            def step(f):
                old = p.live(f)
                p.write(f, total(old, e.value(f)))

            block.add(f"{p.text} += {e.text}", step)

    def element(self, scope):
        """A place inside a list or map that can be written: the guard it needs, the test in Python, the place."""
        p = self.place(scope, lambda t: t[0] in ("List", "Map") and t[1][0] != "Fn", True)
        if not p:
            return None
        key = 0 if p.type[0] == "List" else self.rng.choice("ab")
        found = [Place(f"{p.text}[{key}]" if key == 0 else f'{p.text}["{key}"]', p.type[1], p.name, p.path + (key,))]
        while found[-1].type[0] in ("Struct", "Tup") and self.chance(0.7):
            at, fields = found[-1], self.types.fields(found[-1].type)
            i = self.rng.randrange(len(fields))
            name = f"f{i}" if at.type[0] == "Struct" else str(i)
            found.append(Place(f"{at.text}.{name}", fields[i], at.name, at.path + (i,)))
        if key == 0:
            return f"if {p.text}.len() > 0", lambda f: len(p.live(f)) > 0, found[-1]
        return f'if {p.text}.contains("{key}")', lambda f: key in p.live(f), found[-1]

    def change_element(self, scope, block, depth):
        """A write to, or inside, an element. The value is made before the guard: it may change the list."""
        found = self.element(scope)
        if not found:
            return
        guard, test, p = found
        adds = p.type[0] == "List" and self.chance(0.6)
        t, name, inner = p.type[1] if adds else p.type, self.new("x"), Block()
        self.bind(Scope(scope), block, name, self.value(scope, t, 2), t, False)
        value = Place(name, t, name, ())
        if adds:
            inner.add(f"{p.text}.push({name})", lambda f: p.live(f).append(value.read(f)))
        elif t == INT and self.chance(0.5):
            inner.add(f"{p.text} += {name}", lambda f: p.write(f, total(p.live(f), value.read(f))))
        else:
            inner.add(f"{p.text} = {name}", lambda f: p.write(f, value.read(f)))
        self.two_ways(block, guard, test, inner, "", None)

    def set_entry(self, scope, block, depth):
        p = self.place(scope, lambda t: t[0] == "Map", True)
        if p:
            key, e = self.rng.choice("abk"), self.value(scope, p.type[1], 2, True)

            def step(f):
                v = copy(e.value(f))
                p.live(f)[key] = v

            block.add(f'{p.text}["{key}"] = {e.text}', step)

    def remove_entry(self, scope, block, depth):
        p = self.place(scope, lambda t: t[0] == "Map", True)
        if p:
            key = self.rng.choice("abk")
            block.add(f'_ := {p.text}.remove("{key}")', lambda f: p.live(f).pop(key, None))

    def matched(self, scope, block, depth):
        """`v := match e` with an arm for each variant; the names it binds are parts of `e`."""
        p = self.place(scope, lambda t: t[0] == "Enum")
        if not p:
            return
        t, name, arms = self.rng.choice(self.used), self.new("v"), []
        body = Block()
        for j, fields in enumerate(self.types.variants(p.type)):
            # An arm that takes some values of the variant may stand before the one that takes them all.
            for guarded in [True, False] if fields and self.chance(0.5) else [False]:
                inner = Scope(scope)
                parts = [self.pattern(inner, u, guarded) for u in fields]
                # A number or a text in a pattern leaves values for the next arm; else a guard has to.
                narrow = any(re.search(r'(?<![\w.])["\d]', x) for x, _ in parts)
                guard = self.value(inner, BOOL, 1) if guarded and (not narrow or self.chance(0.3)) else None
                head = (f"C{j}" + (f"({', '.join(x for x, _ in parts)})" if parts else "")
                        + (f" if {guard.text}" if guard else "") + " =>")
                if depth > 0 and self.chance(0.4):
                    e = self.block_value(inner, t, depth - 1)
                    body.lines += [head] + ["    " + x for x in e.lines]
                    e = Expr("", e.run)
                else:
                    e = self.value(inner, t, 2)
                    body.lines.append(f"{head} {e.text}")
                arms.append((j, parts, guard, e))

        def step(f):
            variant, *fields = p.read(f)
            for j, parts, guard, e in arms:
                if j == variant:
                    if all([fits(f, x) for (_, fits), x in zip(parts, fields)]) and (not guard or guard.value(f)):
                        f.names[name] = copy(e.value(f))
                        return

        block.add_block(f"mut {name} := match {p.text}", body, step)
        scope.names[name] = (t, True)

    def pattern(self, scope, t, some=False):
        """A pattern for a value of type `t`: its text, and what binds its names and says whether the value fits.
        Every value fits unless `some`."""
        r = self.rng.random()
        if r < 0.15:
            return "_", lambda f, x: True
        if some and r < 0.5 and t in (INT, U8, STR, BOOL):
            if t == INT and self.chance(0.3):
                low, high = sorted([self.rng.randint(0, 40), self.rng.randint(0, 40)])
                return f"{low}..={high}", lambda f, x: low <= x <= high
            texts, values = zip(*[self.constant(t, 0) for _ in range(self.rng.choice([1, 1, 2]))])
            return " | ".join(dict.fromkeys(texts)), lambda f, x: x in values
        if t[0] == "Tup" and r < 0.6 or t[0] == "Struct" and r < 0.5 or t[0] == "Enum" and some and r < 0.7:
            return self.pattern_of_parts(scope, t, some)
        name = self.new("b")
        scope.names[name] = (t, False)

        def bind(f, x):
            f.names[name] = x
            return True

        return name, bind

    def pattern_of_parts(self, scope, t, some):
        variant, types = [], self.types.fields(t) if t[0] != "Enum" else []
        if t[0] == "Enum":
            rows = self.types.variants(t)
            j = self.rng.randrange(len(rows))
            variant, types = [j], rows[j]
        parts = [self.pattern(scope, u, some) for u in types]
        texts = [x for x, _ in parts]
        if t[0] == "Struct":
            texts = [f"f{i}: {x}" for i, x in enumerate(texts)]
        inner = f"({', '.join(texts)})" if texts else ""
        start = "" if t[0] == "Tup" else f"S{t[1]}" if t[0] == "Struct" else f"C{j}" if inner else f"E{t[1]}.C{j}"

        def fits(f, x):
            n = len(variant)
            return x[:n] == variant and all([fit(f, y) for (_, fit), y in zip(parts, x[n:])])

        return start + inner, fits

    def block_value(self, scope, t, depth):
        """A block that ends with a value of type `t`."""
        inner = Scope(scope)
        block = self.body(inner, 2, depth)
        block.result = self.value(inner, t, 2)
        block.lines.append(block.result.text)
        return block

    def by_blocks(self, scope, block, depth):
        """`v := if c`, with a block that ends with the value on each side."""
        if depth <= 0:
            return
        t, name, test = self.rng.choice(self.used), self.new("v"), self.value(scope, BOOL, 2)
        then, other = self.block_value(scope, t, depth - 1), self.block_value(scope, t, depth - 1)

        def step(f):
            f.names[name] = (then if test.value(f) else other).run(f)

        block.add_block(f"mut {name} := if {test.text}", then, step)
        block.lines += ["else"] + ["    " + x for x in other.lines]
        scope.names[name] = (t, True)

    def change_all(self, scope, block, depth):
        """`for mut x in xs`: the body can't use the list itself."""
        p = self.place(scope, lambda t: t[0] == "List" and t[1][0] != "Fn", True)
        if not p or depth <= 0 or scope.names[p.name][0] == REF:
            return
        name, inner = self.new("w"), Scope(scope, in_loop=True)
        inner.names.pop(p.name)
        inner.names[name] = (p.type[1], True)
        body = self.body(inner, 2, depth - 1)

        def step(f):
            for i in range(len(p.live(f))):
                f.names[name] = Slot(Place("", p.type[1], p.name, p.path + (i,)), f)
                if one_turn(f, body, inner.label):
                    break

        block.add_block(f"for mut {name} in {p.text}", body, step)

    def over_map(self, scope, block, depth):
        p = self.place(scope, lambda t: t[0] == "Map")
        if not p or depth <= 0:
            return
        key, name, inner = self.new("k"), self.new("w"), Scope(scope, in_loop=True)
        inner.names[key], inner.names[name] = (STR, False), (p.type[1], False)
        body = Block()
        self.show(body, Expr(name, lambda f: f.names[name]), p.type[1])
        self.statements_in(inner, body, 2, depth - 1)

        def step(f):
            for f.names[key], f.names[name] in p.read(f).items():
                if one_turn(f, body, inner.label):
                    break

        block.add_block(f"for {key}, {name} in {p.text}", body, step)

    def write_shared(self, scope, block, depth):
        w = self.writer_call(scope)
        if w:
            block.add(f"_ := {w.text}", w.value)

    def print_value(self, scope, block, depth):
        t = self.rng.choice(self.used)
        self.show(block, self.value(scope, t, 3), t)

    def give_up(self, scope, block, depth):
        if scope.kind:
            test, (text, out) = self.value(scope, BOOL, 2), self.failing(scope, 2)
            inner = Block()
            inner.add(text, out)
            self.two_ways(block, f"if {test.text}", test.value, inner, "", None)

    def branch(self, scope, block, depth):
        if depth <= 0:
            return
        test = self.value(scope, BOOL, 2)
        then = self.body(Scope(scope), 2, depth - 1)
        other = self.body(Scope(scope), 2, depth - 1) if self.chance(0.4) else None
        self.two_ways(block, f"if {test.text}", test.value, then, "else", other)

    def loop(self, scope, block, depth):
        if depth <= 0:
            return
        r, name = self.rng.random(), self.new("w")
        inner = Scope(scope, in_loop=True)
        p = self.place(scope, lambda t: t[0] == "List" and t[1][0] != "Fn")
        if p and r < 0.55:
            inner.names[name] = (p.type[1], False)
            head, items = f"for {name} in {p.text}", p.read
        elif p and r < 0.75 and p.type[1][0] != "Opt":
            # Take the elements off a copy, the last one first.
            stack = self.new("st")
            self.bind(Scope(scope), block, stack, Expr(p.text, p.read), p.type, True)
            inner.names[name] = (p.type[1], False)
            head, items = f"while {name} := {stack}.pop()", lambda f: f.names[stack][::-1]
        else:
            n = self.rng.randint(2, 4)
            inner.names[name] = (INT, False)
            head, items = f"for {name} in 0..{n}", lambda f: range(n)
        if depth > 1 and self.chance(0.3):
            inner.label = self.new("lb")
            inner.labels = inner.labels + [inner.label]
            head = f"{inner.label}: {head}"
        body = Block()
        self.show(body, Expr(name, lambda f: f.names[name]), inner.names[name][0])
        self.statements_in(inner, body, 2, depth - 1)

        def step(f):
            for x in items(f):
                f.world.tick()
                f.names[name] = x
                if one_turn(f, body, inner.label):
                    break

        block.add_block(head, body, step)

    def exit_action(self, scope, block, depth):
        """`defer` a print, a push or an assignment, or make a value that has a `drop`."""
        r, quiet = self.rng.random(), Scope(scope, no_try=True, kind=None)
        if r < 0.35:
            t = self.rng.choice(self.used)
            inner = Block()
            self.show(inner, self.value(quiet, t, 2), t)
            block.add("defer " + inner.lines[0], lambda f: f.at_exit(inner.steps[0]))
        elif r < 0.65:
            inner = Block()
            (self.push if r < 0.5 else self.assign)(quiet, inner, depth)
            if inner.lines:
                block.add("defer " + inner.lines[0], lambda f: f.at_exit(inner.steps[0]))
        else:
            self.dropped(scope, block, r < 0.85)

    def dropped(self, scope, block, sure):
        name, n = self.new("rs"), self.value(scope if sure else Scope(scope, no_try=True), INT, 1, True)

        def drop(f):
            f.at_exit(lambda g, v=f.names[name]: g.print(f"drop {v}"))

        if sure:
            def step(f):
                f.names[name] = n.value(f)
                drop(f)

            block.add(f"{name} := Res(n: {n.text})", step)
            return
        error, other = self.new("er"), Block()
        other.add(f'print("no {{{error}}}")', lambda f: f.print(f"no nb {f.names[name]}"))
        if not self.leave(scope, other):
            return

        def step(f):
            f.names[name] = n.value(f)
            if f.names[name] % 2 != 0:
                other.run(f)
            drop(f)

        block.add_block(f"{name} := mk({n.text}) else {error}", other, step)

    # ---- traits

    def method(self, frame, value, t, name, *args):
        g = self.methods[(t, name)]
        return call(frame.world, ["self", *(n for n, _, _ in g.params)], [value, *args], g.body)

    def trait_values(self, scope, block, depth):
        """A list of values of different types behind one trait: change them, then ask each."""
        found = [(n, t) for n, (t, _) in scope.names.items() if t in self.traits]
        if not found:
            return
        picked = [self.rng.choice(found) for _ in range(self.rng.randint(2, 3))]
        items, x = self.new("os"), self.new("o")

        def make(f):
            f.names[items] = [[t, Place(n, t, n, ()).read(f)] for n, t in picked]

        block.add(f"mut {items} := List[any Tr]()", make)
        for n, _ in picked:
            block.add(f"{items}.push({n})", None)
        if self.chance(0.5):
            k = self.value(scope, INT, 1, True)
            inner = Block()
            inner.add(f"{x}.step({k.text})", None)

            def change(f):
                for item in f.names[items]:
                    t, f.names[x] = item
                    self.method(f, Slot(Place(x, t, x, ()), f), t, "step", k.value(f))
                    item[1] = f.names[x]

            block.add_block(f"for mut {x} in {items}", inner, change)
        inner = Block()
        inner.add(f'print("{{{x}.tag()}} {{{x}.val()}} {{{x}.chk({x}.val()) else 77}}")', None)

        def ask(f):
            for t, v in f.names[items]:
                tag, val = self.method(f, v, t, "tag"), self.method(f, v, t, "val")
                try:
                    checked = self.method(f, v, t, "chk", self.method(f, v, t, "val"))
                except Failure:
                    checked = 77
                f.print(f"{tag} {val} {checked}")

        block.add_block(f"for {x} in {items}", inner, ask)

    def write_traits(self, out):
        for t in self.traits:
            for name in ("val", "tag", "step", "chk"):
                self.methods[(t, name)] = None
        for t in self.traits:
            me = Scope(names={"self": (t, False)}, no_try=True)
            val, tag = Block(), Block()
            val.result, tag.result = self.value_without_traits(me, INT), self.value_without_traits(me, STR)
            out.append(f"impl Tr for {self.types.name(t)}")
            out += ["    fn val(self) int", "        " + val.result.text]
            self.methods[(t, "val")] = Function("val", [], INT, None, val)
            if self.chance(0.5):
                out += ["    fn tag(self) str", "        " + tag.result.text]
            else:
                tag.result = Expr("", lambda f, t=t: f"<{self.method(f, f.names['self'], t, 'val')}>")
            self.methods[(t, "tag")] = Function("tag", [], STR, None, tag)
            k = ("k", INT, False)
            step = self.body(Scope(names={"self": (t, True), "k": (INT, False)}, no_try=True), 2, 1)
            out += ["    fn step(mut self, k int)"] + ["        " + x for x in step.lines]
            self.methods[(t, "step")] = Function("step", [k], None, None, step)
            asked = Scope(names={"self": (t, False), "k": (INT, False)}, kind="named")
            check = Block()
            self.give_up(asked, check, 1)
            check.result = self.value(asked, U8, 2)
            out += ["    fn chk(self, k int) u8 ! Er"] + ["        " + x for x in check.lines]
            out += ["        " + check.result.text, ""]
            self.methods[(t, "chk")] = Function("chk", [k], U8, "named", check)

    def value_without_traits(self, scope, t):
        """`val` and `tag` ask no `val`, or two types could ask each other for ever."""
        kept, self.traits = self.traits, []
        e = self.value(scope, t, 2, True)
        self.traits = kept
        return e

    # ---- the whole program

    def writer(self, k):
        """A function that changes the shared object."""
        scope, body = Scope(names={"c": (REF, True)}, no_try=True), Block()
        for _ in range(self.rng.randint(1, 3)):
            p = self.place(scope, lambda t: True, True)
            if p.type[0] == "List" and self.chance(0.5):
                x, inner = self.literal(p.type[1], True), Block()
                inner.add(f"{p.text}.push({x.text})", lambda f, p=p, x=x: p.live(f).append(x.value(f)))
                self.two_ways(body, f"if {p.text}.len() < 6", lambda f, p=p: len(p.live(f)) < 6, inner, "", None)
            else:
                x = self.literal(p.type, True)
                body.add(f"{p.text} = {x.text}", lambda f, p=p, x=x: p.write(f, x.value(f)))
        p = self.place(scope, INT)
        body.result = Expr(p.text, p.read)
        return Function(f"wr{k}", [("c", REF, False)], INT, None, body)

    def function(self, k):
        """A function, a method of a struct, or a generic function, whose body knows its type only as `T`."""
        r, kept = self.rng.random(), self.used
        if r < 0.2:
            row = list_of(OPEN)
            self.used = [OPEN, OPEN, row, row, ("Opt", OPEN), ("Map", OPEN), ("Tup", OPEN, INT), INT, STR, list_of(INT),
                         *self.types.generics, *self.types.generics]
        owners = [u for u in self.types.generics if u[0] == "Struct"]
        if r < 0.1 and owners:
            way, me = "method", self.rng.choice(owners)
        elif 0.2 <= r < 0.45 and self.traits:
            way, me = "method", self.rng.choice(self.traits)
        else:
            way, me = "generic" if r < 0.2 else "plain", None
        g = self.function_of(k, way, me)
        self.used, self.field_names = kept, []
        return g

    def function_of(self, k, way, me):
        rng = self.rng
        kind = rng.choice(["named", "named", "other", "union", "text", "fail", "inferred", "opt", "opt", None, None, None])
        t = rng.choice(self.used if kind else self.used + self.fn_types)
        if kind == "text" and t == STR:
            t = INT
        if kind == "inferred" and t[0] == "Tup":
            t = U8
        params = [(f"p{k}c", REF, False)] if self.chance(0.5) else []
        for i in range(rng.randint(0, 3)):
            params.append((f"p{k}x{i}", rng.choice(self.used + self.fn_types), False))
        if self.chance(0.3):
            params.append((f"p{k}m", rng.choice([u for u in self.used if u[0] in ("List", "Struct", "Map")]), True))
        name = f"f{k}"
        if way == "generic":
            t = rng.choice([u for u in self.used if is_open(u) and not (kind == "opt" and u[0] == "Opt")])
            if kind == "inferred" and t[0] == "Tup":
                t = OPEN
            params.append((f"p{k}t", OPEN, False))
        elif way == "method":
            name = f"S{me[1]}.m{k}"
            if is_open(me):
                if kind == "opt" and t[0] == "Opt":
                    t = OPEN
                params.append((f"p{k}t", OPEN, False))
            # `f0` to the one before this are functions the body may call.
            self.field_names = [f"f{i}" for i in range(k, len(self.types.fields(me)))]
            params = [("self", me, self.chance(0.5))] + [(self.new("q"), u, m) for _, u, m in params if not m]
        scope = Scope(kind=kind, gives_none=t[0] == "Opt", functions=len(self.declared), no_try=not kind)
        scope.names = {n: (u, m) for n, u, m in params}
        body = Block()
        body.add(f'print("f{k}")', lambda f: f.print(f"f{k}"))
        self.statements_in(scope, body, self.statements, 2)
        if kind:
            self.give_up(scope, body, 2)
        # A number that ends a function which can fail is an `int` to the checker (type.num.13).
        body.result = self.value(scope, t, 2, not kind)
        # The last line may be a call that fails in the same way: its failure is the function's own.
        same = [g for g in self.declared
                if g.result == t and not is_open(t) and g.kind == kind and kind and not g.takes_mut()]
        tail = self.call_of(scope, rng.choice(same), 2) if same and self.chance(0.4) else None
        if tail:
            def passed(f):
                try:
                    return tail.value(f)
                except Failure as failure:
                    raise Leave(failure) from None

            body.result = Expr(tail.text, passed)
        return Function(name, params, t, kind, body)

    def function_text(self, g):
        params = ", ".join(f"{'mut ' if m else ''}{n}{'' if n == 'self' else ' ' + self.types.name(t)}"
                           for n, t, m in g.params)
        generic = "[T]" if any(is_open(t) for _, t, _ in g.params) and not g.is_method() else ""
        fails = "!" if g.kind == "inferred" else ""
        return ([f"fn {g.name}{generic}({params}) {fails}{self.types.name(g.result)}{KINDS[g.kind]}"]
                + ["    " + x for x in g.body.lines] + ["    " + g.body.result.text, ""])

    def write(self):
        """The text of the program; `self.main` is what it does."""
        traits, functions = [], []
        self.write_traits(traits)
        for k in range(2):
            self.declared.append(self.writer(k))
        for k in range(self.functions):
            self.declared.append(self.function(k))
        for g in self.declared:
            functions += self.function_text(g)
        scope, self.main = Scope(functions=len(self.declared), no_try=True), Block()
        shared = self.literal(self.types.shared, True)

        def make(f):
            f.names["c"] = Cell(shared.value(f))

        self.main.add(f"c := ref {shared.text}", make)
        scope.names["c"] = (REF, False)
        for t in self.types.declared:
            self.bind(scope, self.main, self.new("m"), self.literal(t, False), t, True)
        self.statements_in(scope, self.main, 4 * self.statements, 2)
        for name, (t, _) in scope.names.items():
            if self.printable(t):
                self.show(self.main, Place(name, t, name, ()).as_expr(), t)
        self.main.add('print("{c}")', lambda f: f.print(
            "ref " + self.types.quoted(f.names["c"].value, self.types.shared)))
        helpers = [line for _, lines in self.helpers.values() for line in lines]
        return "\n".join(self.types.declarations() + HEAD.split("\n") + helpers + traits + functions
                         + ["fn main()"] + ["    " + x for x in self.main.lines]) + "\n"
