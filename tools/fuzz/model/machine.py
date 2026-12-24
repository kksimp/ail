"""Runs the generated program in Python: what a place, a block, a `defer`, a failure and a call do.

An expression is an Expr: its AIL text, and a function that works out its value in a Frame. A value that is
read is always a copy, so nothing here shares an object that AIL would not share.
"""

from values import Cell, TooLong, copy

LIMIT = 20000


class Failure(Exception):
    """An error value on its way: `text` is what `"{e}"` gives, `name` and `values` its variant."""

    def __init__(self, name, text, *values):
        self.name, self.text, self.values = name, text, values


class Leave(Exception):
    """A `?` or `return E` that leaves the function: with a Failure, or with None for `none`."""

    def __init__(self, failure):
        self.failure = failure


class Absent(Exception):
    """A `?` on `none` inside a value that has an `else`."""


class LeaveLoop(Exception):
    """`break` (`ends`) or `continue`, of the innermost loop or of the one with `label`."""

    def __init__(self, ends, label=None):
        self.ends, self.label = ends, label


def one_turn(frame, body, label):
    """Run the body of a loop once: whether the loop ends there."""
    try:
        body.run(frame)
    except LeaveLoop as way:
        if way.label not in (None, label):
            raise
        return way.ends
    return False


class World:
    """What all frames of a run share: the lines printed and the number of calls."""

    def __init__(self):
        self.out, self.calls = [], 0

    def tick(self):
        self.calls += 1
        if self.calls > LIMIT:
            raise TooLong()


class Frame:
    def __init__(self, world, names):
        self.world, self.names, self.blocks = world, dict(names), []

    def print(self, line):
        self.world.out.append(line)

    def at_exit(self, action):
        """`action` runs when the innermost block ends, the last one first (own.defer.1)."""
        self.blocks[-1].append(action)


class Slot:
    """What a `mut` parameter holds: the caller's place."""

    def __init__(self, place, frame):
        self.place, self.frame = place, frame


class Expr:
    def __init__(self, text, value):
        self.text, self.value = text, value


class Place:
    """A name and the fields after it. It is looked up each time, as a write goes to what is there then."""

    def __init__(self, text, type_, name, path):
        self.text, self.type, self.name, self.path = text, type_, name, path

    def root(self, frame):
        v = frame.names[self.name]
        if isinstance(v, Slot):
            v = v.place.live(v.frame)
        return v.value if isinstance(v, Cell) and self.path else v

    def live(self, frame):
        v = self.root(frame)
        for i in self.path:
            v = v[i]
        return v

    def read(self, frame):
        return copy(self.live(frame))

    def as_expr(self):
        return Expr(self.text, self.read)

    def write(self, frame, value):
        if self.path:
            v = self.root(frame)
            for i in self.path[:-1]:
                v = v[i]
            v[self.path[-1]] = value
            return
        slot = frame.names[self.name]
        if isinstance(slot, Slot):
            slot.place.write(slot.frame, value)
        else:
            frame.names[self.name] = value


class Block:
    """Statements, each a function of the frame, and the value of the last line when there is one."""

    def __init__(self):
        self.lines, self.steps, self.result = [], [], None

    def add(self, text, step):
        self.lines.append(text)
        if step:
            self.steps.append(step)

    def add_block(self, head, block, step):
        """A statement with a block under it."""
        self.lines.append(head)
        self.lines += ["    " + x for x in block.lines]
        self.steps.append(step)

    def run(self, frame):
        exits = []
        frame.blocks.append(exits)
        try:
            for step in self.steps:
                step(frame)
            return copy(self.result.value(frame)) if self.result else None
        finally:
            # The block's own list stays the innermost while its actions run.
            while exits:
                exits.pop()(frame)
            frame.blocks.pop()


def call(world, params, args, body):
    """Call a function; one that fails raises its Failure."""
    world.tick()
    frame = Frame(world, zip(params, args))
    try:
        return body.run(frame)
    except Leave as way_out:
        if way_out.failure is None:
            return None
        raise way_out.failure from None


def total(a, b):
    """`a + b`, which a loop may double again and again: a program that overflows is no test here."""
    if abs(a + b) >= 2**62:
        raise TooLong()
    return a + b


def capture(frame, names):
    """What a function literal keeps: a copy of each local it names (type.fn.5)."""
    kept = {}
    for n in names:
        v = frame.names[n]
        kept[n] = v.place.read(v.frame) if isinstance(v, Slot) else copy(v)
    return kept


def closure(frame, names, params, body):
    """A function value; `body` is an Expr or a Block."""
    world, kept = frame.world, capture(frame, names)

    def run(*args):
        world.tick()
        inner = Frame(world, kept)
        inner.names.update(zip(params, args))
        if isinstance(body, Expr):
            return copy(body.value(inner))
        return body.run(inner)

    return run
