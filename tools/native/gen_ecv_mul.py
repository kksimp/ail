#!/usr/bin/env python3
"""Writes compiler/rt/native/tls_ecv_mul.ail: Montgomery multiplication for the two limb counts of
ECDSA verification (#1972).

P-384 (14 limbs of 28 bits) is `ecv_mul` of tls_ecv.ail fully unrolled, the running sum in locals.
P-256 (10 limbs of 28 bits, also its order) packs its operands into four 64-bit words, multiplies
with the high-half product (`mulhi_u64`, type.num.22) and unpacks, with R = 2^256 (`ecv_ctx` sets
that up and keeps -1/m mod 2^64 and the modulus as words after the scratch numbers).

    python3 tools/native/gen_ecv_mul.py > compiler/rt/native/tls_ecv_mul.ail
"""

M28 = 268435455
EXTRA = 4 + 3 * 10 + 12 + 12 * 10  # words before the 64-bit constants of a k = 10 context


def gen14():
    k = 14
    L = []
    w = L.append
    w(f"## `d = a * b / R mod m` for k = {k}: `ecv_mul` with its loops written out.")
    w(f"fn ecv_mul{k}(c int, d int, a int, b int)")
    w("    minv := load64(c + 8)")
    w("    m := c + 32")
    for j in range(k):
        w(f"    b{j} := load64(b + {8 * j})")
        w(f"    m{j} := load64(m + {8 * j})")
    for j in range(k + 1):
        w(f"    mut t{j} := 0")
    for i in range(k):
        w(f"    a{i} := load64(a + {8 * i})")
        w(f"    s{i} := t0 + a{i} * b0")
        w(f"    q{i} := (s{i} * minv).bit_and(BIG_MASK)")
        w(f"    mut r{i} := (s{i} + q{i} * m0).shr(BIG_BITS)")
        for j in range(1, k):
            w(f"    v{i}_{j} := t{j} + a{i} * b{j} + q{i} * m{j} + r{i}")
            w(f"    t{j - 1} = v{i}_{j}.bit_and(BIG_MASK)")
            w(f"    r{i} = v{i}_{j}.shr(BIG_BITS)")
        w(f"    x{i} := t{k} + r{i}")
        w(f"    t{k - 1} = x{i}.bit_and(BIG_MASK)")
        w(f"    t{k} = x{i}.shr(BIG_BITS)")
    w("    t := c + 32 + 24 * " + str(k))
    for j in range(k + 1):
        w(f"    store64(t + {8 * j}, t{j})")
    w(f"    if t{k} != 0 or ecv_cmp(t, m, {k}) >= 0")
    w(f"        ecv_sub_raw(d, t, m, {k})")
    w("    else")
    w(f"        ecv_copy(d, t, {k})")
    return "\n".join(L) + "\n"


def pack(name, src):
    """Four words `name`0..3 from the ten limbs `src`0..9."""
    L = []
    for j in range(4):
        parts = []
        for i in range(10):
            lo, hi = 28 * i, 28 * i + 28
            if hi <= 64 * j or lo >= 64 * j + 64:
                continue
            if lo >= 64 * j:
                sh = lo - 64 * j
                parts.append(f"{src}{i}" if sh == 0 else f"{src}{i}.shl({sh})")
            else:
                parts.append(f"{src}{i}.shr({64 * j - lo})")
        L.append(f"    {name}{j} := " + parts[0] + "".join(f".bit_or({q})" for q in parts[1:]))
    return L


def unpack(src, tgt):
    """Store the ten limbs of the words `src`0..3 at `tgt`."""
    L = []
    for i in range(10):
        lo = 28 * i
        j = lo // 64
        sh = lo - 64 * j
        if lo + 28 <= 64 * j + 64:
            e = f"{src}{j}.shr({sh}).bit_and({M28})" if sh else f"{src}{j}.bit_and({M28})"
        elif j == 3:
            e = f"{src}{j}.shr({sh}).bit_and({(1 << (64 - sh)) - 1})"
        else:
            low = (1 << (64 - sh)) - 1
            e = f"{src}{j}.shr({sh}).bit_and({low}).bit_or({src}{j + 1}.shl({64 - sh}).bit_and({M28}))"
        L.append(f"    store64({tgt} + {8 * i}, {e})")
    return L


def ult(x, y):
    return f"({x}.bit_xor(sg) < {y}.bit_xor(sg))"


def gen10():
    L = []
    w = L.append
    uid = [0]

    def mac(t, x, y, carry):
        """(t, carry) = t + x * y + carry as unsigned 128-bit arithmetic: the names of the new pair."""
        uid[0] += 1
        n = uid[0]
        w(f"    lo{n} := {x} * {y}")
        w(f"    hi{n} := mulhi_u64({x}, {y})")
        w(f"    s{n} := lo{n} + {t}")
        w(f"    r{n} := s{n} + {carry}")
        w(f"    k{n} := hi{n} + (if {ult(f's{n}', f'lo{n}')} then 1 else 0) + (if {ult(f'r{n}', f's{n}')} then 1 else 0)")
        return f"r{n}", f"k{n}"

    w("## `d = a * b / 2^256 mod m` for k = 10 (P-256 and its order): the operands as four 64-bit words, CIOS over")
    w("## `mulhi_u64`, the result back in ten limbs. `ecv_ctx` keeps -1/m mod 2^64 and the modulus as four words")
    w("## after the scratch numbers.")
    w("fn ecv_mul10(c int, d int, a int, b int)")
    w("    sg := 1.shl(63)")
    w(f"    ex := c + {8 * EXTRA}")
    w("    np := load64(ex)")
    for j in range(4):
        w(f"    q{j} := load64(ex + {8 + 8 * j})")
    for i in range(10):
        w(f"    a{i} := load64(a + {8 * i})")
        w(f"    b{i} := load64(b + {8 * i})")
    L.extend(pack("x", "a"))
    L.extend(pack("y", "b"))
    for j in range(4):
        w(f"    mut t{j} := 0")
    w("    mut t4 := 0")
    for i in range(4):
        carry = "0"
        for j in range(4):
            nt, carry = mac(f"t{j}", f"x{i}", f"y{j}", carry)
            w(f"    t{j} = {nt}")
        w(f"    e{i} := t4 + {carry}")
        w(f"    f{i} := if {ult(f'e{i}', 't4')} then 1 else 0")
        w(f"    m{i} := t0 * np")
        # t0 + m * q0 has a zero low word, and carries exactly when t0 is not zero.
        w(f"    mut z{i} := mulhi_u64(m{i}, q0) + (if t0 != 0 then 1 else 0)")
        for j in range(1, 4):
            nt, carry = mac(f"t{j}", f"m{i}", f"q{j}", f"z{i}")
            w(f"    t{j - 1} = {nt}")
            w(f"    z{i} = {carry}")
        w(f"    g{i} := e{i} + z{i}")
        w(f"    t3 = g{i}")
        w(f"    t4 = f{i} + (if {ult(f'g{i}', f'e{i}')} then 1 else 0)")
    # t - q with borrows; t is the answer when it is below q.
    w("    h0 := t0 - q0")
    w(f"    mut bw := if {ult('t0', 'q0')} then 1 else 0")
    for j in range(1, 4):
        w(f"    p{j} := t{j} - q{j}")
        w(f"    h{j} := p{j} - bw")
        w(f"    bw = (if {ult(f't{j}', f'q{j}')} then 1 else 0) + (if {ult(f'p{j}', 'bw')} then 1 else 0)")
    w("    if t4 != 0 or bw == 0")
    w("        t0 = h0")
    w("        t1 = h1")
    w("        t2 = h2")
    w("        t3 = h3")
    L.extend(unpack("t", "d"))
    return "\n".join(L) + "\n"


print("""## Runtime: part of the AIL native runtime; linked into user executables
## under the Runtime Exception (see LICENSE).
##
## This file is generated by tools/native/gen_ecv_mul.py. Do not edit; run the generator.
""")
print(gen10())
print(gen14(), end="")
