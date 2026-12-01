#!/usr/bin/env python3
"""Extracts the constant tables of the AV1 specification (the default CDFs and
the other fixed tables of the decoding process) so std.image.avif can embed them.

    python3 tools/avif/gen_tables.py SPEC.html            # inventory: name, dims, count, range
    python3 tools/avif/gen_tables.py SPEC.html --ail      # std/image/avif_data.ail on stdout

SPEC.html is the published AV1 bitstream and decoding process specification,
https://aomediacodec.github.io/av1-spec/ (Alliance for Open Media; royalty-free
under the AOMedia patent licence, see NOTICE). Only the tables are read; the
decoder is written in AIL from the specification's text (no libaom or dav1d code).
"""

import html
import math
import re
import sys


def load_tables(path):
    src = open(path, encoding="utf-8", errors="ignore").read()
    # Only the code blocks hold the tables; drop the markup inside them.
    blocks = re.findall(r"<pre class=\"highlight\"><code>(.*?)</code></pre>", src, re.S)
    tables = {}
    order = []
    symbolic = []
    for b in blocks:
        text = html.unescape(re.sub(r"<[^>]+>", "", b))
        for m in re.finditer(r"(\w+)\s*((?:\[[^\]]*\]\s*)+)=\s*\{", text):
            name = m.group(1)
            start = m.end() - 1
            depth = 0
            i = start
            while True:
                c = text[i]
                if c == "{":
                    depth += 1
                elif c == "}":
                    depth -= 1
                    if depth == 0:
                        break
                i += 1
            body = re.sub(r"/\*.*?\*/", "", text[start : i + 1], flags=re.S)
            if re.search(r"(?<![0-9a-fA-FxX])[A-Za-z_]\w*", re.sub(r"0[xX][0-9a-fA-F]+", "", body)):
                symbolic.append(name)
                continue
            # Elements are numbers or small products such as `160*128`.
            vals = []
            dims = []
            stack = []
            for ch in re.finditer(r"[{}]|[^{},]+", body):
                t = ch.group(0)
                if t == "{":
                    stack.append(0)
                elif t == "}":
                    n = stack.pop()
                    d = len(stack)
                    while len(dims) <= d:
                        dims.append(0)
                    dims[d] = max(dims[d], n)
                    if stack:
                        stack[-1] += 1
                elif t.strip():
                    expr = t.strip()
                    assert re.fullmatch(r"[-0-9a-fA-FxX*+ ()]+", expr), (name, expr)
                    vals.append(int(eval(expr)))
                    stack[-1] += 1
            if name not in tables:
                order.append(name)
            tables[name] = (dims, vals)
    return order, tables, symbolic


def main():
    path = sys.argv[1]
    order, tables, symbolic = load_tables(path)
    if "--ail" not in sys.argv and "--test" not in sys.argv:
        total = 0
        for n in order:
            dims, vals = tables[n]
            total += len(vals)
            print(f"{n:48} dims={dims} n={len(vals)} min={min(vals)} max={max(vals)}")
        print(len(order), "numeric tables,", total, "values")
        print("symbolic (written by hand):", " ".join(symbolic))
        return
    if "--test" in sys.argv:
        sys.stdout.write(emit_test(order, tables, "--out" in sys.argv))
        return
    sys.stdout.write(emit(order, tables))


def emit_test(order, tables, expected):
    """tests/cases/avif_tables.ail (every table: length and sum) or, with --out, its expected output
    computed here from the specification, not by the AIL code under test."""
    out = []
    for n in order:
        vals = tables[n][1]
        if expected:
            out.append(f"{snake(n)} {len(vals)} {sum(vals)}")
        else:
            out.append(f'    show("{snake(n)}", av1tab.{snake(n)}())')
    if expected:
        return "\n".join(out) + "\n"
    head = [
        "# Every table of std.image.av1tab: its length and the sum of its values. The expected output is",
        "# computed from the AV1 specification by tools/avif/gen_tables.py --test --out, not by this code.",
        "use std.image.av1tab",
        "",
        "fn show(name str, t List[int])",
        "    mut sum := 0",
        "    for x in t",
        "        sum += x",
        '    print("{name} {t.len()} {sum}")',
        "",
        "fn main()",
    ]
    return "\n".join(head + out) + "\n"


CHUNK = 4000  # hex characters per string literal, a multiple of 4


def snake(name):
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", name).lower().replace("__", "_")


def pack(vals):
    """(width, signed, bytes): 1 byte for 0..255, 2 bytes unsigned for 0..65535, else 2 bytes signed."""
    lo, hi = min(vals), max(vals)
    if lo >= 0 and hi <= 255:
        return 1, False, bytes(vals)
    if lo >= 0 and hi <= 65535:
        return 2, False, b"".join(v.to_bytes(2, "little") for v in vals)
    assert -32768 <= lo and hi <= 32767, (lo, hi)
    return 2, True, b"".join(v.to_bytes(2, "little", signed=True) for v in vals)


def check_cdfs(order, tables):
    """Every innermost row of a default CDF is non-decreasing and ends 32768, 0."""
    for n in order:
        if not (n.startswith("Default_") and n.endswith("_Cdf")):
            continue
        dims, vals = tables[n]
        k = dims[-1]
        assert len(vals) % k == 0, n
        for i in range(0, len(vals), k):
            row = vals[i : i + k]
            ok = row[-2] == 32768 and row[-1] == 0 and all(a <= b for a, b in zip(row[:-1], row[1:-1]))
            assert ok, (n, i, row)


def emit(order, tables):
    for n in order:
        dims, vals = tables[n]
        assert math.prod(dims) == len(vals), n
    check_cdfs(order, tables)
    out = []
    w = out.append
    w("## Runtime: part of the AIL standard library (std.image.av1tab, ADR 1433).")
    w("##")
    w("## Generated by tools/avif/gen_tables.py from the tables of the AV1 bitstream and")
    w("## decoding process specification (Alliance for Open Media, royalty-free under the")
    w("## AOMedia patent licence, see NOTICE). Do not edit; run the generator.")
    w("##")
    w("## Each table is a flat list in row-major order; `dims` says its shape. Values are")
    w("## stored as hex text (1 byte each when they fit in 0..255, else 2 bytes little-endian,")
    w("## signed when a value is negative) and unpacked on the first call of its function.")
    w("")
    w("fn load(chunks List[str], width int, signed bool) List[int]")
    w("    mut out := List[int]()")
    w("    for c in chunks")
    w('        b := bytes.from_hex(c) else b""')
    w("        if width == 1")
    w("            for x in b")
    w("                out.push(x.to_int())")
    w("        else")
    w("            mut i := 0")
    w("            while i + 1 < b.len()")
    w("                v := b[i].to_int() + b[i + 1].to_int() * 256")
    w("                out.push(if signed and v >= 32768 then v - 65536 else v)")
    w("                i += 2")
    w("    out")
    w("")
    for n in order:
        dims, vals = tables[n]
        width, signed, raw = pack(vals)
        hx = raw.hex()
        chunks = [hx[i : i + CHUNK] for i in range(0, len(hx), CHUNK)]
        fn = snake(n)
        w(f"## {n}{''.join('[' + str(d) + ']' for d in dims)}")
        w(f"pub fn {fn}() List[int]")
        one = f'    load(["{chunks[0]}"], {width}, {"true" if signed else "false"})' if len(chunks) == 1 else ""
        if one and len(one) <= 100:
            w(one)
        elif len(chunks) == 1:
            w("    load(")
            w(f'        ["{chunks[0]}"],')
            w(f"        {width},")
            w(f"        {'true' if signed else 'false'},")
            w("    )")
        else:
            w("    load(")
            w("        [")
            for c in chunks:
                w(f'            "{c}",')
            w("        ],")
            w(f"        {width},")
            w(f"        {'true' if signed else 'false'},")
            w("    )")
        w("")
    return "\n".join(out).rstrip("\n") + "\n"


if __name__ == "__main__":
    main()
