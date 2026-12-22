#!/usr/bin/env python3
"""Rewrites the files `ail fmt --check` names, and proves that only layout changed (fmt.fill, ADR 1673).

    python3 tools/fmt/reformat.py [--bin ./ail] [--list] [FILE...]

FILE defaults to every tracked `.ail` file that has a list with one number per line. The steps, any
failure exits 1:

1. `ail fmt --check FILE...` names those that change. Other files that aren't canonical (fixtures) are left alone.
2. `ail fmt` rewrites exactly those files.
3. Each file is compared with what it was, by this script and not by the formatter: outside comments and
   strings all whitespace is dropped, and so is a comma before a closing bracket; the rest, comments and
   strings included, must be byte for byte the same and in the same order.
4. `ail fmt --check` on the same files names none, so a second run changes nothing.

`--list` stops after step 1. Nothing is committed.
"""
import os
import re
import subprocess
import sys

NUMBER_LINE = re.compile(r"\[\n\s*-?[0-9][0-9a-zA-Z_.+-]*,\n")


def tables():
    """The tracked `.ail` files with a list that has a number alone on its first line."""
    out = subprocess.run(["git", "ls-files", "*.ail"], capture_output=True, text=True, check=True).stdout.split("\n")
    return [f for f in out if f and os.path.isfile(f) and NUMBER_LINE.search(open(f, encoding="utf-8", errors="replace").read())]


def run(binary, args):
    return subprocess.run([binary, "fmt", *args], capture_output=True, text=True)


def unformatted(binary, paths):
    r = run(binary, ["--check", *paths])
    names = re.findall(r"^--- (.+)$", r.stdout, flags=re.M)
    names = [n for n in dict.fromkeys(names) if os.path.isfile(n)]
    if r.returncode not in (0, 1) or (r.returncode == 1 and not names):
        sys.exit(f"ail fmt --check failed ({r.returncode}):\n{r.stdout}{r.stderr}")
    return names


def pieces(src):
    """The text of `src` without its layout: a list of code characters, whole strings and whole comments."""
    out = []
    i, n = 0, len(src)
    while i < n:
        c = src[i]
        if c == "#":
            j = src.find("\n", i)
            j = n if j < 0 else j
            out.append(src[i:j].rstrip())
            i = j
        elif c in "\"'":
            j = string_end(src, i)
            out.append(src[i:j])
            i = j
        elif c.isspace():
            # A gap between two words stays a gap: `1 2` is not `12`.
            j = i
            while j < n and src[j].isspace():
                j += 1
            if out and j < n and word(out[-1][-1]) and word(src[j]):
                out.append(" ")
            i = j
        else:
            if c in ")]}" and out and out[-1] == ",":
                out.pop()
            out.append(c)
            i += 1
    return out


def word(c):
    return c.isalnum() or c == "_"


def string_end(src, i):
    """The end of the string or character at `src[i]`, `{...}` parts with their own strings included."""
    q = src[i]
    if src.startswith(q * 3, i):
        j = src.find(q * 3, i + 3)
        return len(src) if j < 0 else j + 3
    j, depth = i + 1, 0
    while j < len(src):
        c = src[j]
        if c == "\\":
            j += 2
        elif depth > 0 and c in "\"'":
            j = string_end(src, j)
        elif c == "{" and q == '"':
            depth += 1
            j += 1
        elif c == "}" and depth > 0:
            depth -= 1
            j += 1
        elif c == q and depth == 0:
            return j + 1
        elif c == "\n":
            return j
        else:
            j += 1
    return j


def main():
    args = sys.argv[1:]
    binary, only_list = "./ail", False
    if "--bin" in args:
        at = args.index("--bin")
        binary = args[at + 1]
        del args[at : at + 2]
    if "--list" in args:
        only_list = True
        args.remove("--list")
    names = unformatted(binary, args or tables())
    print("\n".join(names))
    print(f"{len(names)} file(s) to reformat")
    if only_list or not names:
        return
    before = {f: open(f, encoding="utf-8", newline="").read() for f in names}
    r = run(binary, names)
    if r.returncode != 0:
        sys.exit(f"ail fmt failed:\n{r.stdout}{r.stderr}")
    bad = 0
    cut = 0
    for f in names:
        after = open(f, encoding="utf-8", newline="").read()
        cut += before[f].count("\n") - after.count("\n")
        a, b = pieces(before[f]), pieces(after)
        if a != b:
            bad += 1
            at = next((k for k, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
            print(f"DIFFERENT {f}: {''.join(a[at : at + 30])!r} became {''.join(b[at : at + 30])!r}")
    again = unformatted(binary, names)
    for f in again:
        print(f"NOT STABLE {f}")
    if bad or again:
        sys.exit("REFORMAT RED")
    print(f"REFORMAT GREEN: {len(names)} file(s), {cut} fewer lines, same tokens and comments, stable")


if __name__ == "__main__":
    main()
