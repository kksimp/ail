#!/usr/bin/env python3
"""Writes the test data of tests/cases/av1_symbols: streams made by an arithmetic *encoder*
derived from the decoding process of the AV1 specification (8.2), not from the AIL decoder.

    python3 tools/avif/symbol_fixtures.py SPEC.html

The encoder tracks the interval of the decoder's value: after a symbol with thresholds
cur and prev (8.2.6) the offset grows by cur and the range becomes prev - cur; renormalising
by b bits scales both by 2^b. At the end any value inside the interval works; the value is
written as the bits the decoder reads, inverted (the decoder keeps SymbolValue as the
complement of the stream). Adaptation uses the formulas of 8.2.6. Output: for each of two
modes (adaptive and static) a .bin stream, and one shared .ops file (what to decode) and
.out file (the expected symbols).
"""

import os
import random
import sys

sys.path.insert(0, os.path.dirname(__file__))
import gen_tables

OUT = "tests/data/av1"


def floor_log2(x):
    return x.bit_length() - 1


def adapt(cdf, at, n, sym):
    cnt = cdf[at + n]
    rate = 3 + (cnt > 15) + (cnt > 31) + min(floor_log2(n), 2)
    tmp = 0
    for i in range(n - 1):
        if i == sym:
            tmp = 32768
        if tmp < cdf[at + i]:
            cdf[at + i] -= (cdf[at + i] - tmp) >> rate
        else:
            cdf[at + i] += (tmp - cdf[at + i]) >> rate
    if cnt < 32:
        cdf[at + n] += 1


class Enc:
    def __init__(self, update):
        self.low = 0
        self.shift = 0
        self.rng = 32768
        self.update = update

    def thresholds(self, cdf, at, n):
        cur = []
        for s in range(n):
            f = 32768 - cdf[at + s]
            cur.append((((self.rng >> 8) * (f >> 6)) >> 1) + 4 * (n - s - 1))
        return cur

    def encode(self, cdf, at, n, sym):
        cur = self.thresholds(cdf, at, n)
        hi = self.rng if sym == 0 else cur[sym - 1]
        lo = cur[sym]
        self.low += lo
        self.rng = hi - lo
        bits = 15 - floor_log2(self.rng)
        self.rng <<= bits
        self.low <<= bits
        self.shift += bits
        if self.update:
            adapt(cdf, at, n, sym)

    def bool(self, b):
        self.encode([16384, 32768, 0], 0, 2, b)

    def finish(self):
        total = 15 + self.shift
        x = self.low
        assert x < (1 << total)
        bits = [((x >> (total - 1 - i)) & 1) ^ 1 for i in range(total)]
        while len(bits) % 8:
            bits.append(0)
        return bytes(int("".join(map(str, bits[i : i + 8])), 2) for i in range(0, len(bits), 8))


def main():
    spec = sys.argv[1]
    order, tables, _ = gen_tables.load_tables(spec)
    names = [("Default_Skip_Cdf", 2), ("Default_Intra_Frame_Y_Mode_Cdf", 13), ("Default_Coeff_Base_Cdf", 4), ("Default_Eob_Pt_16_Cdf", 5)]
    rnd = random.Random(1759)
    ops = []
    for i in range(3000):
        k = rnd.randrange(0, 6)
        if k < 4:
            name, n = names[k]
            rows = len(tables[name][1]) // (n + 1)
            # A skewed pick of the row so adaptation runs deep.
            row = rnd.randrange(0, min(rows, 3)) if rnd.random() < 0.8 else rnd.randrange(0, rows)
            ops.append((k, row))
        elif k == 4:
            ops.append((4, 0))
        else:
            ops.append((5, 0))
    os.makedirs(OUT, exist_ok=True)
    expected = None
    for mode, update in (("symbols", True), ("symbols_static", False)):
        cdfs = [list(tables[n][1]) for n, _ in names]
        enc = Enc(update)
        res = []
        for kind, row in ops:
            if kind < 4:
                n = names[kind][1]
                cdf = cdfs[kind]
                at = row * (n + 1)
                # Choose a symbol with the current distribution, so the data is typical.
                p = [(cdf[at + s] - (cdf[at + s - 1] if s else 0)) for s in range(n)]
                sym = rnd.choices(range(n), weights=[max(x, 1) for x in p])[0]
                enc.encode(cdf, at, n, sym)
                res.append(sym)
            elif kind == 4:
                b = rnd.randrange(2)
                enc.bool(b)
                res.append(b)
            else:
                v = rnd.randrange(256)
                for j in range(8):
                    enc.bool((v >> (7 - j)) & 1)
                res.append(v)
        open(f"{OUT}/{mode}.bin", "wb").write(enc.finish())
        if expected is None:
            open(f"{OUT}/symbols.ops", "w").write("\n".join(f"{k} {r}" for k, r in ops) + "\n")
        expected = expected or []
        expected.append(res)
    with open("tests/cases/av1_symbols.out", "w") as f:
        for mode, res in zip(("adaptive", "static"), expected):
            f.write(f"{mode} {len(res)} {sum(res)}\n")
            f.write(" ".join(map(str, res[:40])) + "\n")
            f.write(" ".join(map(str, res[-40:])) + "\n")


main()
