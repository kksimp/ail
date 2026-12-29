"""Types, values and their text form, as AIL defines them (docs/spec/04-types.md).

A type is a tuple: ("int",), ("List", t), ("Map", t) with text keys, ("Opt", t), ("Tup", t1, t2, ..),
("Struct", k), ("Enum", k), ("Fn", (params..), result), or ("Ref",), the one shared object of a program.
A generic struct or enum has the type given for its parameter as a third part: ("Struct", k, ("int",)).

A value is a plain Python value: a list for a list, a struct (its fields) and a tuple, [variant, fields..]
for an enum, a dict for a map, None for `none`, a Python function for a function value, a Cell for a `ref`.
"""

INT, U8, STR, BOOL, FLOAT = ("int",), ("u8",), ("str",), ("bool",), ("float",)
REF = ("Ref",)
OPEN = ("T",)  # the type parameter of a generic function
WORDS = ["a", "bb", "", "q w", "a longer text, kept outside"]


def list_of(t):
    return ("List", t)


def is_open(t):
    """Whether type `t` has the type parameter in it."""
    return t == OPEN or any(is_open(x) for x in t[1:] if isinstance(x, tuple))


def closed(t, own):
    """`t` with the type `own` for the type parameter."""
    return own if t == OPEN else tuple(closed(x, own) if isinstance(x, tuple) and x else x for x in t)


def own_type(t, wanted):
    """The type that makes the open type `t` equal `wanted`, or None."""
    if t == OPEN:
        return wanted
    if t[0] != wanted[0] or len(t) != len(wanted):
        return None
    if t[0] in ("Struct", "Enum") and t[1] != wanted[1]:
        return None
    for a, b in zip(t[1:], wanted[1:]):
        if isinstance(a, tuple) and is_open(a):
            return own_type(a, b)
    return None


class Cell:
    """The object behind a `ref`: every copy of the reference is the same Cell."""

    def __init__(self, value):
        self.value = value


BIG = 10000


class TooLong(Exception):
    """The program runs too long, counts too far or keeps too much, to be a useful test."""


def copy(v):
    if isinstance(v, (list, str)) and len(v) > BIG:  # a loop may double it again and again
        raise TooLong()
    if isinstance(v, list):
        return [copy(x) for x in v]
    if isinstance(v, dict):
        return {k: copy(x) for k, x in v.items()}
    return v


class Types:
    """The structs and enums of one program."""

    def __init__(self, rng):
        self.rng = rng
        self.structs, self.enums = [], []
        self.generics = []  # the generic ones, whose fields are written with `T`
        declared = []
        for _ in range(4):
            if rng.random() < 0.3:
                self.generic(declared)
            elif rng.random() < 0.35:
                variants = range(rng.randint(2, 3))
                self.enums.append([[self.random(1, declared) for _ in range(rng.randint(0, 2))] for _ in variants])
                declared.append(("Enum", len(self.enums) - 1))
            else:
                self.structs.append([self.random(2, declared) for _ in range(rng.randint(1, 4))])
                declared.append(("Struct", len(self.structs) - 1))
        self.declared = declared
        shared = [self.random(2, declared) for _ in range(rng.randint(3, 5))]
        self.structs.append(shared + [INT, declared[-1], declared[0], list_of(rng.choice(declared))])
        self.shared = ("Struct", len(self.structs) - 1)

    def generic(self, declared):
        rng = self.rng
        kind, table = rng.choice([("Struct", self.structs), ("Enum", self.enums)])
        rows = [[self.random(1, declared) if rng.random() < 0.3 else
                 rng.choice([OPEN, OPEN, list_of(OPEN), ("Opt", OPEN), ("Map", OPEN), ("Tup", OPEN, INT)])
                 for _ in range(rng.randint(1, 3))] for _ in range(1 if kind == "Struct" else 2)]
        t = (kind, len(table), OPEN)
        self.generics.append(t)
        table.append(rows[0] if kind == "Struct" else rows + [[]])
        choices = [INT, STR, U8, BOOL, FLOAT, list_of(INT), *declared]
        declared.extend(closed(t, own) for own in rng.sample(choices, rng.randint(1, 2)))

    def random(self, depth, declared):
        rng, r = self.rng, self.rng.random()
        if depth <= 0 or r < 0.4:
            return rng.choice([INT, INT, STR, STR, U8, BOOL, FLOAT])
        inner = self.random(depth - 1, declared)
        if r < 0.6:
            return list_of(inner)
        if r < 0.68:
            return ("Map", inner)
        if r < 0.78:
            return inner if inner[0] in ("Opt", "u8") else ("Opt", inner)
        if r < 0.85:
            return ("Tup", inner, self.random(depth - 1, declared))
        return rng.choice(declared) if declared else list_of(inner)

    def fields(self, t):
        """The types of the fields of a struct or tuple."""
        return self.filled(self.structs[t[1]], t) if t[0] == "Struct" else t[1:]

    def variants(self, t):
        """The types of the fields of each variant of an enum."""
        return [self.filled(row, t) for row in self.enums[t[1]]]

    def filled(self, row, t):
        return [closed(x, t[2]) for x in row] if len(t) == 3 else row

    def name(self, t):
        kind = t[0]
        if kind == "List":
            return f"List[{self.name(t[1])}]"
        if kind == "Map":
            return f"Map[str, {self.name(t[1])}]"
        if kind == "Opt":
            return f"{self.name(t[1])}?"
        if kind == "Tup":
            return "(" + ", ".join(self.name(x) for x in t[1:]) + ")"
        if kind in ("Struct", "Enum"):
            return f"{kind[0]}{t[1]}" + (f"[{self.name(t[2])}]" if len(t) == 3 else "")
        if kind == "Fn":
            return "fn(" + ", ".join(self.name(x) for x in t[1]) + ") " + self.name(t[2])
        if kind == "Ref":
            return "ref " + self.name(self.shared)
        return kind

    def declared_rows(self, kind, table):
        """The structs or enums to declare: the name of each, and its fields or variants."""
        for k, rows in enumerate(table):
            yield self.name((kind, k, OPEN) if (kind, k, OPEN) in self.generics else (kind, k)), rows

    def declarations(self):
        out = []
        for name, variants in self.declared_rows("Enum", self.enums):
            out.append(f"enum {name}")
            for j, fields in enumerate(variants):
                out.append(f"    C{j}" + (f"({self.params(fields)})" if fields else ""))
            out.append("")
        for name, fields in self.declared_rows("Struct", self.structs):
            out.append(f"struct {name}")
            out += [f"    f{i} {self.name(t)}" for i, t in enumerate(fields)]
            out.append("")
        return out

    def params(self, fields):
        return ", ".join(f"f{i} {self.name(t)}" for i, t in enumerate(fields))

    def settled(self, t):
        """Whether a literal of type `t` has that type where nothing says which type is wanted."""
        if t[0] in ("u8", "Opt", "Fn"):
            return False
        if t[0] in ("List", "Map", "Tup"):
            return all(self.settled(x) for x in t[1:])
        return True

    def quoted(self, v, t):
        """The text of a value inside another value."""
        kind = t[0]
        if kind == "Opt":
            return "none" if v is None else self.quoted(v, t[1])
        if kind == "str":
            return '"' + v.replace("\\", "\\\\").replace('"', '\\"') + '"'
        if kind == "bool":
            return "true" if v else "false"
        if kind == "List":
            return "[" + ", ".join(self.quoted(x, t[1]) for x in v) + "]"
        if kind == "Map":
            return "{" + ", ".join(f'"{k}": {self.quoted(x, t[1])}' for k, x in v.items()) + "}"
        if kind == "Tup":
            return "(" + ", ".join(self.quoted(x, u) for x, u in zip(v, t[1:])) + ")"
        if kind == "Struct":
            return self.named_fields(f"S{t[1]}", v, self.fields(t))
        if kind == "Enum":
            fields = self.variants(t)[v[0]]
            name = f"E{t[1]}.C{v[0]}"
            return self.named_fields(name, v[1:], fields) if fields else name
        return repr(v)

    def named_fields(self, name, values, types):
        return name + "(" + ", ".join(f"f{i}: {self.quoted(x, u)}" for i, (x, u) in enumerate(zip(values, types))) + ")"

    def text(self, v, t):
        """What `"{v}"` gives: a text without its quotes."""
        if v is not None and t[0] == "Opt":
            return self.text(v, t[1])
        return v if t[0] == "str" and v is not None else self.quoted(v, t)
