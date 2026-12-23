#!/usr/bin/env python3
"""Hand-made hostile inputs that random damage won't find: deep nesting, huge sizes and counts.

Usage: python3 tools/fuzz/decoders/hostile.py DRIVE WORK

Runs each through DRIVE under /usr/bin/time's peak-memory count and prints the outcome.
"""
import gzip, json, os, struct, subprocess, sys, time, zlib

drive, work = sys.argv[1], sys.argv[2]
os.makedirs(work, exist_ok=True)


def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))


def st(header, body=b""):
    return struct.pack("<Q", len(header)) + header + body


def glb(j, binary=b""):
    j += b" " * (-len(j) % 4)
    out = struct.pack("<I4s", len(j), b"JSON") + j
    if binary:
        out += struct.pack("<I4s", len(binary), b"BIN\0") + binary
    return struct.pack("<4sII", b"glTF", 2, 12 + len(out)) + out


def varint(n):
    o = bytearray()
    while True:
        o.append((n & 127) | (128 if n > 127 else 0))
        n >>= 7
        if not n:
            return bytes(o)


def pb(num, val):
    return varint(num << 3 | 2) + varint(len(val)) + val


def ebml(i, body):
    return i + b"\x01" + len(body).to_bytes(7, "big") + body


N = 1_000_000
cases = []


def add(kind, name, data):
    cases.append((kind, name, data))


add("safetensors", "deep-json", st(b'{"a":' * N + b"1" + b"}" * N))
add("safetensors", "deep-array", st(b'{"a":' + b"[" * N + b"]" * N + b"}"))
add("glb", "deep-json", glb(b'{"asset":' + b"[" * N + b"]" * N + b"}"))
add("glb", "node-cycle", glb(json.dumps({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
                                         "nodes": [{"children": [1]}, {"children": [0]}]}).encode()))
tree = [{"children": [i + 1, i + 1]} for i in range(40)] + [{}]
add("glb", "node-dag", glb(json.dumps({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
                                      "nodes": tree}).encode()))
add("glb", "node-chain", glb(json.dumps({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
                                        "nodes": [{"children": [i + 1]} for i in range(200000)] + [{}]}).encode()))
add("glb", "huge-accessor", glb(json.dumps({
    "asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}],
    "meshes": [{"primitives": [{"attributes": {"POSITION": 0}}]}],
    "accessors": [{"componentType": 5126, "count": 2000000000, "type": "VEC3"}]}).encode()))
add("obj", "many-corner-face", ("v 0 0 0\nf" + " 1" * N + "\n").encode())
add("obj", "huge-index", b"v 0 0 0\nf 99999999999999999999 -99999999999999999999 1\n")
g = b""
for _ in range(2000):
    g = pb(1, pb(5, pb(6, g) if g else b"x"))
add("onnx", "deep-graph", pb(7, g))
nest = b""
for _ in range(100000):
    nest = ebml(b"\xa0", nest)
add("webm", "deep-blocks", ebml(b"\x1a\x45\xdf\xa3", b"") + ebml(b"\x18\x53\x80\x67", ebml(b"\x1f\x43\xb6\x75", nest)))
for n in [1000, 100000]:
    box = b""
    for _ in range(n):
        box = struct.pack(">I4s", len(box) + 8, b"trak") + box
    add("mp4", f"nested-{n}", struct.pack(">I4s", len(box) + 8, b"moov") + box)

add("png", "huge", b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 2**31 - 1, 2**31 - 1, 8, 6, 0, 0, 0))
    + chunk(b"IDAT", zlib.compress(b"\0" * 100)) + chunk(b"IEND", b""))
add("png", "bomb", b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 16, 16, 8, 6, 0, 0, 0))
    + chunk(b"IDAT", zlib.compress(b"\0" * (1 << 30), 9)) + chunk(b"IEND", b""))
add("png", "text-bomb", b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 0, 0, 0, 0))
    + chunk(b"iCCP", b"x\0\0" + zlib.compress(b"\0" * (1 << 30), 9))
    + chunk(b"IDAT", zlib.compress(b"\0\0")) + chunk(b"IEND", b""))
add("gif", "huge", b"GIF89a" + struct.pack("<HHBBB", 65535, 65535, 0, 0, 0) + b"\x2c" + struct.pack("<HHHHB", 0, 0, 65535, 65535, 0) + b"\x02\x01\x00\x00;")
add("jpg", "huge", b"\xff\xd8\xff\xc0\x00\x0b\x08\xff\xff\xff\xff\x01\x01\x11\x00\xff\xd9")
add("jpg", "many-scans", b"\xff\xd8\xff\xdb\x00\x43\x00" + b"\x01" * 64 + b"\xff\xc2\x00\x0b\x08\x10\x00\x10\x00\x01\x01\x11\x00"
    + b"\xff\xc4\x00\x14\x00\x01" + b"\0" * 15 + b"\x00" + b"\xff\xda\x00\x08\x01\x01\x00\x00\x00\x00" * 20000 + b"\xff\xd9")
add("wav", "huge-data", b"RIFF\xff\xff\xff\xffWAVEfmt \x10\0\0\0\x01\0\xff\xff\x44\xac\0\0\0\0\0\0\x02\0\x10\0data\xff\xff\xff\xff\0\0")
frame = b"\xff\xf8\x79\x18\x00\xff\xfe\x00" + b"\x00\x00\x00" * 8 + b"\x00\x00"
add("flac", "constant-frames", b"fLaC\x80\x00\x00\x22" + struct.pack(">HH", 65535, 65535) + bytes(6)
    + ((44100 << 44) | (7 << 41) | (15 << 36)).to_bytes(8, "big") + bytes(16) + frame * 20000)
add("tar", "huge-size", b"a".ljust(100, b"\0") + b"0000644\0" * 3 + b"\x80" + b"\xff" * 11 + b"0" * 11 + b"\0" + b" " * 8 + b"0" + bytes(355))
add("gzip", "bomb", gzip.compress(b"\0" * (1 << 31), 9))
add("zlib", "bomb", zlib.compress(b"\0" * (1 << 31), 9))

for kind, name, data in cases:
    f = f"{work}/{kind}.{name}"
    open(f, "wb").write(data)
    open(f"{work}/list", "w").write(f + "\n")
    start = time.time()
    try:
        r = subprocess.run(["/usr/bin/time", "-f", "PEAK %M", drive, kind, f"{work}/list"], capture_output=True,
                           text=True, errors="replace", timeout=60)
        lines = r.stderr.split("\n")
        peak = next((int(l.split()[1]) // 1024 for l in lines if l.startswith("PEAK ")), 0)
        trap = next((l[l.find(" ", 5) + 1:] for l in lines if l.startswith("TRAP ")), "")
        out = trap or ("ok" if "DONE" in lines else f"died {r.returncode}: " + " | ".join(lines[1:4]))
    except subprocess.TimeoutExpired:
        peak, out = 0, "hang: over 60 s"
    print(f"{kind:12} {name:18} {len(data):>9} B {time.time() - start:5.1f} s {peak:6} MB  {out[:150]}", flush=True)
