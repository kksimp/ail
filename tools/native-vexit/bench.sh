#!/usr/bin/env bash
# Wall time of the search-loop vector passes (native.vec.15, ADR 1716) on this host: lzr and the kernels of
# tools/perfbench/micro/early_exit.ail, built by this tree's compiler with the passes on and with
# AIL_OPT_OFF=vexit. From the repository root: tools/native-vexit/bench.sh   (one core, about 3 minutes after
# the builds; needs python3). Prints medians for lzr and ns a call for each kernel, off / on.
set -eu
cd "$(dirname "$0")/../.."
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
for p in tools/perfbench/big/lzr.ail tools/perfbench/micro/early_exit.ail; do
  n="$(basename "$p" .ail)"
  ./ail build "$p" -o "$work/${n}_on" > /dev/null 2>&1
  AIL_OPT_OFF=vexit ./ail build "$p" -o "$work/${n}_off" > /dev/null 2>&1
done
uname -sm
git rev-parse --short HEAD
python3 - "$work" <<'PY'
import subprocess, sys, time, os, resource, statistics
d = sys.argv[1]
env = dict(os.environ, AIL_THREADS="1")
def user(args):
    r0 = resource.getrusage(resource.RUSAGE_CHILDREN)
    out = subprocess.run(args, capture_output=True, text=True, env=env).stdout
    r1 = resource.getrusage(resource.RUSAGE_CHILDREN)
    return r1.ru_utime - r0.ru_utime, out
bins = [d + "/lzr_off", d + "/lzr_on"]
res = {b: [] for b in bins}
outs = {}
for _ in range(7):
    for b in bins:
        t, outs[b] = user([b, "12000000"])
        res[b].append(t)
base = statistics.median(res[bins[0]])
for b in bins:
    m = statistics.median(res[b])
    print("%-8s med %.3f s  min %.3f s  rel %.3f" % (os.path.basename(b), m, min(res[b]), m / base))
print("lzr output same:", outs[bins[0]] == outs[bins[1]])
kinds = ["find8", "match8", "find64", "match64", "find32", "quote"]
def best(b, kind, run, passes):
    m = 1e9
    out = ""
    for _ in range(5):
        t0 = time.perf_counter()
        out = subprocess.run([b, kind, str(run), str(passes)], capture_output=True, text=True, env=env).stdout
        m = min(m, time.perf_counter() - t0)
    return m, int(out.split(":")[1].split()[0]), out
setup = {v: best(d + "/early_exit_" + v, "find8", 16, 0)[0] for v in ("off", "on")}
print("ns a call, off / on, by elements before the stop")
print("| run | " + " | ".join(kinds) + " |")
for run in [1, 2, 4, 8, 16, 64, 256, 4096]:
    row = []
    for k in kinds:
        passes = 60 if run < 64 else 300
        o, c, oo = best(d + "/early_exit_off", k, run, passes)
        n, c2, on = best(d + "/early_exit_on", k, run, passes)
        cell = "%.1f / %.1f" % ((o - setup["off"]) / c * 1e9, (n - setup["on"]) / c * 1e9)
        row.append(cell if oo == on else cell + " DIFF")
    print("| %d | " % run + " | ".join(row) + " |", flush=True)
PY
