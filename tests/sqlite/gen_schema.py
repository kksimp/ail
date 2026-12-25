#!/usr/bin/env python3
"""Writes schema.db and the expected output of tests/cases/std_sqlite_schema.ail with the real SQLite.

    python3 tests/sqlite/gen_schema.py            # from the repository root

Each table's CREATE TABLE text has something that is not a plain list of columns: comments, quoted
names, keys over the same column twice, a descending key, a generated column.
"""
import os
import sqlite3

TABLES = [
    ("notes", "CREATE TABLE notes(\n  id INTEGER PRIMARY KEY, -- the id (a number, unique)\n  body TEXT, /* a, b */\n  score REAL\n)"),
    ("quoted", "CREATE TABLE quoted(\"a \"\"b\"\"\" TEXT, `c``d` REAL, [e,f] REAL DEFAULT 'x UNIQUE, y')"),
    ("down", "CREATE TABLE down(id INTEGER PRIMARY KEY DESC, n REAL)"),
    ("named", "CREATE TABLE named(id INTEGER, n REAL, CONSTRAINT \"the key\" PRIMARY KEY (id))"),
    ("twice", "CREATE TABLE twice(a TEXT UNIQUE, b REAL, UNIQUE(b, a), PRIMARY KEY(a), UNIQUE(b, a))"),
    ("virtual_x", "CREATE TABLE virtual_x(virtual_id INTEGER UNIQUE PRIMARY KEY, \"without rowid\" REAL)"),
]


def show(v):
    if v is None:
        return "NULL"
    if isinstance(v, str):
        return "'" + v.replace("'", "''") + "'"
    return repr(v)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    path = os.path.join(here, "schema.db")
    if os.path.exists(path):
        os.remove(path)
    db = sqlite3.connect(path)
    db.execute("PRAGMA page_size=512")
    out = []
    for name, sql in TABLES:
        db.execute(sql)
        cols = [r[1] for r in db.execute(f"PRAGMA table_info({name})")]
        for k in (3, 1, 2):
            db.execute(f"INSERT INTO {name} VALUES({','.join('?' * len(cols))})", [k] * len(cols))
        out.append(f"{name}: {'; '.join(cols)}")
        for r in db.execute(f"SELECT rowid, * FROM {name} ORDER BY rowid"):
            out.append(f"  {r[0]}: {', '.join(show(v) for v in r[1:])}")
        made = [r[0] for r in db.execute("SELECT name FROM sqlite_schema WHERE type='index' AND tbl_name=? ORDER BY rowid", (name,))]
        out.append(f"  indexes: {', '.join(made)}")
    # A whole REAL and the INTEGER of the same value are one key, -0.0 is 0, and above 2 to the 53rd
    # power an INTEGER is still compared exactly.
    db.execute("CREATE TABLE nums(v UNIQUE)")
    for v in (2, 2.0, 0.0, -0.0, 0, 9007199254740992.0, 9007199254740993, 9007199254740992, 9007199254740991):
        try:
            db.execute("INSERT INTO nums VALUES(?)", (v,))
            out.append(f"{show(v)}: ok")
        except sqlite3.IntegrityError as e:
            out.append(f"{show(v)}: {e}")
    out.append(", ".join(show(r[0]) for r in db.execute("SELECT v FROM nums ORDER BY v")))
    db.execute("CREATE TABLE strict_t(a INT, b TEXT) STRICT")
    for a, b in (("7", 5), ("x", "y"), (1, b"\x01")):
        try:
            db.execute("INSERT INTO strict_t VALUES(?, ?)", (a, b))
            out.append(", ".join(show(v) for v in db.execute("SELECT * FROM strict_t").fetchone()))
        except sqlite3.IntegrityError as e:
            out.append(str(e))
    db.execute("DROP TABLE nums")
    db.execute("DROP TABLE strict_t")
    db.commit()
    db.execute("VACUUM")
    db.close()
    text = "\n".join(out) + "\n"
    with open(os.path.join(here, "../cases/std_sqlite_schema.out"), "w") as f:
        f.write(text)


main()
