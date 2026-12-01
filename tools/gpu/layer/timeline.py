#!/usr/bin/env python3
"""Turns the raw lines of tools/gpu/layer/timeline.ail into a CSV timeline of one token and a summary.

Usage: timeline.py RAW.txt OUT_PREFIX   (writes OUT_PREFIX-optsN.csv, OUT_PREFIX-optsN-bw.csv and prints the summary)

Phase A gives the true layout of a token: CPU intervals and each command buffer's commit, device start and device end.
Phase B gives the device time of each dispatch alone in a command buffer. A dispatch is placed inside its command buffer of
phase A in order, its phase-B time scaled so the buffer's dispatches fill the buffer's busy time (the factor is reported).
"""
import re
import statistics
import sys

CEIL = 82.5  # GB/s, the M2's measured read ceiling
LAYER = ["norm1", "qkv", "rope", "scores", "softmax", "blocks", "attn_sum", "o", "norm2", "gate_up", "swiglu", "down"]
TAIL = ["final_norm", "head", "argmax"]


def mat_bytes(rows, cols, group=64):
    return rows * cols // 2 + 4 * rows * (cols // group)


BYTES = {
    "qkv": mat_bytes(2048, 1536),
    "o": mat_bytes(1536, 1536),
    "gate_up": mat_bytes(17920, 1536),
    "down": mat_bytes(1536, 8960),
    "head": mat_bytes(151936, 1536),
}

CHUNK = re.compile(r"chunk (\d+): committed ([\d.]+) start ([\d.]+) end ([\d.]+) gap (-?[\d.]+) ms")
CHUNKS = re.compile(r"chunks: wall ([\d.]+) ms, device busy ([\d.]+) ms, last end to wake ([\d.]+) ms")
TOKEN = re.compile(r"gpu token \d+: inputs ([\d.]+) ms \(x ([\d.]+), rope ([\d.]+), tables ([\d.]+)\), jobs ([\d.]+) ms, run ([\d.]+) ms, read ([\d.]+) ms")


def parse(lines):
    """-> list of runs: {opts, sizes, A: [rep], B: [rep]} with rep = {chunks: [(commit, start, end)], wall, token: {...}}"""
    runs = []
    cur = None
    rep = None
    for ln in lines:
        ln = ln.strip()
        m = re.match(r"TIMELINE device (.*) pos (\d+) opts (\d+) reps (\d+)", ln)
        if m:
            cur = {"device": m.group(1), "pos": int(m.group(2)), "opts": int(m.group(3)), "A": [], "B": [], "sizes": []}
            runs.append(cur)
            continue
        if cur is None:
            continue
        m = re.match(r"TIMELINE ([AB]) (\d+) begin", ln)
        if m:
            rep = {"chunks": [], "phase": m.group(1)}
            continue
        m = re.match(r"TIMELINE ([AB]) (\d+) end wall ([\d.]+) ms", ln)
        if m and rep is not None:
            rep["wall"] = float(m.group(3))
            cur[m.group(1)].append(rep)
            rep = None
            continue
        m = re.match(r"TIMELINE plan chunks \[(.*)\]", ln)
        if m:
            cur["sizes"] = [int(v) for v in m.group(1).split(",")]
            continue
        if rep is None:
            continue
        m = CHUNK.search(ln)
        if m:
            rep["chunks"].append((float(m.group(2)), float(m.group(3)), float(m.group(4))))
            continue
        m = CHUNKS.search(ln)
        if m:
            rep["run_wall"], rep["busy"], rep["wake"] = (float(m.group(k)) for k in (1, 2, 3))
            continue
        m = TOKEN.search(ln)
        if m:
            keys = ["inputs", "x", "rope", "tables", "jobs", "run", "read"]
            rep["token"] = {k: float(m.group(i + 1)) for i, k in enumerate(keys)}
    return runs


def names(sizes):
    total = sum(sizes)
    body = total - len(TAIL)
    # 28 layers of 12 jobs, or of 11 where the gate and up product also does the SwiGLU
    if body % 28 == 0 and body // 28 == 12:
        layer = LAYER
    elif body % 28 == 0 and body // 28 == 11:
        layer = [n for n in LAYER if n != "swiglu"]
    else:
        return [("job%d" % k, -1) for k in range(total)]
    out = [(n, l) for l in range(28) for n in layer]
    return out + [(n, -1) for n in TAIL]


def build(run):
    """The rows (t0, t1, track, name, layer, bytes, gbps, note) of the median token of phase A."""
    a = sorted([r for r in run["A"] if "token" in r and r["chunks"]], key=lambda r: r["wall"])
    if not a:
        return None
    tok = a[len(a) // 2]
    nm = names(run["sizes"])
    # median device time of each dispatch alone (phase B)
    per = []
    for k in range(len(nm)):
        vals = [r["chunks"][k][2] - r["chunks"][k][1] for r in run["B"] if len(r["chunks"]) == len(nm)]
        per.append(statistics.median(vals) if vals else 0.0)
    rows = []
    t = tok["token"]
    at = 0.0
    for name, label in (("x", "write the input"), ("rope", "compute rope tables"), ("tables", "write rope tables")):
        rows.append((at, at + t[name], "cpu", label, -1, 0, 0.0, "GPU idle: nothing committed yet"))
        at += t[name]
    at = t["inputs"]
    rows.append((at, at + t["jobs"], "cpu", "build jobs", -1, 0, 0.0, "GPU idle: nothing committed yet"))
    run0 = t["inputs"] + t["jobs"]
    prev_commit = 0.0
    for i, (commit, _s, _e) in enumerate(tok["chunks"]):
        rows.append((run0 + prev_commit, run0 + commit, "cpu", "encode+commit buffer %d" % i, -1, 0, 0.0, ""))
        prev_commit = commit
    last_end = tok["chunks"][-1][2]
    rows.append((run0 + prev_commit, run0 + last_end + tok.get("wake", 0.0), "cpu", "wait for the device", -1, 0, 0.0, ""))
    rows.append((run0 + last_end + tok.get("wake", 0.0), run0 + last_end + tok.get("wake", 0.0) + t["read"], "cpu", "read token", -1, 0, 0.0, ""))
    # device track
    k = 0
    factors = []
    prev_end = None
    for i, (commit, start, end) in enumerate(tok["chunks"]):
        if prev_end is None:
            rows.append((0.0, run0 + commit, "idle", "waiting for the CPU (first commit)", -1, 0, 0.0, "CPU-bound"))
            rows.append((run0 + commit, run0 + start, "idle", "commit to device start", -1, 0, 0.0, "submit latency"))
        elif start > prev_end:
            why = "CPU-bound" if commit > prev_end else "between command buffers"
            rows.append((run0 + prev_end, run0 + start, "idle", "gap before buffer %d" % i, -1, 0, 0.0, why))
        n = run["sizes"][i] if i < len(run["sizes"]) else 0
        alone = per[k:k + n]
        tot = sum(alone)
        f = (end - start) / tot if tot > 0 else 0.0
        factors.append(f)
        cur = start
        for j in range(n):
            d = alone[j] * f
            name, layer = nm[k + j]
            b = BYTES.get(name, 0)
            gbps = b / 1e9 / (d / 1e3) if d > 0 else 0.0
            rows.append((run0 + cur, run0 + cur + d, "gpu", name, layer, b, gbps, "alone %.1f us" % (alone[j] * 1000.0)))
            cur += d
        k += n
        prev_end = end
    # The wall time the tool measured includes printing the timing lines; the token ends when the wait returns and the
    # token is read.
    wall = run0 + prev_end + tok.get("wake", 0.0) + t["read"]
    rows.append((run0 + prev_end, wall, "idle", "device done, CPU waking and reading", -1, 0, 0.0, "wake latency"))
    return {"rows": rows, "wall": wall, "tok": tok, "factors": factors, "per": per, "names": nm}


def summarize(run, tl, out):
    rows, wall = tl["rows"], tl["wall"]
    gpu = [r for r in rows if r[2] == "gpu"]
    idle = [r for r in rows if r[2] == "idle"]
    dur = lambda rs: sum(r[1] - r[0] for r in rs)
    prod = [r for r in gpu if r[5] > 0]
    small = [r for r in gpu if r[5] == 0]
    fast = [r for r in prod if r[6] >= 70.0]
    total_bytes = sum(r[5] for r in prod)
    p = lambda v: "%5.2f ms %5.1f%%" % (v, 100.0 * v / wall)
    out.append("== opts %d, position %d, %s: token %.2f ms (without the printing of the probe)" % (run["opts"], run["pos"], run["device"], wall))
    out.append("  weight bytes read %.3f GB; at %.1f GB/s that is %.2f ms; whole-token average %.1f GB/s" % (
        total_bytes / 1e9, CEIL, total_bytes / 1e9 / CEIL * 1e3, total_bytes / 1e9 / (wall / 1e3)))
    out.append("  device in a product at >= 70 GB/s      " + p(dur(fast)))
    out.append("  device in a product below 70 GB/s      " + p(dur(prod) - dur(fast)))
    out.append("  device in small jobs (no weight reads) " + p(dur(small)))
    cpu_bound = [r for r in idle if r[7] == "CPU-bound"]
    out.append("  device idle, waiting for the CPU       " + p(dur(cpu_bound)))
    out.append("  device idle, other (submit, gaps, wake)" + p(dur(idle) - dur(cpu_bound)))
    out.append("  inside the products, time above bytes / %.1f GB/s: %.2f ms" % (
        CEIL, dur(prod) - total_bytes / 1e9 / CEIL * 1e3))
    fs = tl["factors"]
    out.append("  dispatch time in the token / alone in a command buffer: median %.2f (min %.2f, max %.2f)" % (
        statistics.median(fs), min(fs), max(fs)))
    out.append("  by job (count, in-token us each, GB/s, ms a token):")
    order = []
    agg = {}
    for r in gpu:
        if r[3] not in agg:
            agg[r[3]] = []
            order.append(r[3])
        agg[r[3]].append(r)
    for n in order:
        rs = agg[n]
        d = dur(rs)
        b = sum(r[5] for r in rs)
        g = "%5.1f GB/s" % (b / 1e9 / (d / 1e3)) if b else "          "
        out.append("    %-10s x%-3d %7.1f us  %s  %6.2f ms" % (n, len(rs), 1000.0 * d / len(rs), g, d))
    out.append("  largest idle intervals:")
    for r in sorted(idle, key=lambda r: r[0] - r[1])[:6]:
        out.append("    %7.3f to %7.3f ms  %6.3f ms  %s (%s)" % (r[0], r[1], r[1] - r[0], r[3], r[7]))
    out.append("  CPU intervals:")
    for r in rows:
        if r[2] == "cpu" and not r[3].startswith("encode"):
            out.append("    %7.3f to %7.3f ms  %6.3f ms  %s" % (r[0], r[1], r[1] - r[0], r[3]))
    enc = [r for r in rows if r[2] == "cpu" and r[3].startswith("encode")]
    out.append("    encode and commit of %d command buffers: %.3f ms in all (overlaps the device)" % (len(enc), dur(enc)))


def bandwidth(tl, step=0.25):
    """Weight bytes read in each `step` ms of the token, as GB/s."""
    wall = tl["wall"]
    n = int(wall / step) + 1
    acc = [0.0] * n
    for r in tl["rows"]:
        if r[2] != "gpu" or r[5] == 0 or r[1] <= r[0]:
            continue
        rate = r[5] / (r[1] - r[0])
        b = int(r[0] / step)
        while b < n and b * step < r[1]:
            lo, hi = max(r[0], b * step), min(r[1], (b + 1) * step)
            if hi > lo:
                acc[b] += rate * (hi - lo)
            b += 1
    return [(b * step, acc[b] / 1e9 / (step / 1e3)) for b in range(n)]


def main():
    raw, prefix = sys.argv[1], sys.argv[2]
    runs = parse(open(raw, errors="replace").read().splitlines())
    out = []
    for idx, run in enumerate(runs):
        tl = build(run)
        if tl is None:
            out.append("== opts %d: no complete token in the raw lines" % run["opts"])
            continue
        summarize(run, tl, out)
        with open("%s-run%d-opts%d.csv" % (prefix, idx, run["opts"]), "w") as f:
            f.write("t_start_ms,t_end_ms,track,name,layer,weight_bytes,gb_per_s,note\n")
            for r in sorted(tl["rows"], key=lambda r: (r[0], r[2])):
                f.write("%.4f,%.4f,%s,%s,%d,%d,%.1f,%s\n" % r)
        with open("%s-run%d-opts%d-bw.csv" % (prefix, idx, run["opts"]), "w") as f:
            f.write("t_ms,gb_per_s\n")
            for t, g in bandwidth(tl):
                f.write("%.2f,%.1f\n" % (t, g))
    print("\n".join(out))


if __name__ == "__main__":
    main()
