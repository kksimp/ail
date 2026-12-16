#!/usr/bin/env python3
"""Executed NOPs as a share of executed instructions (native.jump.1, S5 of the speed plan).

    tools/perfbench/nopcount.py EXE [ARGS...]

Runs EXE under callgrind (AIL_THREADS=1, setarch -R) with per-instruction counts, and joins them with
`objdump -d`: a NOP is `nop`, `nopw`, `nopl` or `xchg %ax,%ax`, with any `cs`/`ds`/`data16` prefix. Needs valgrind and
objdump. Prints one line: instructions, NOPs and their share."""
import collections, os, re, subprocess, sys, tempfile

exe, args = sys.argv[1], sys.argv[2:]
out = tempfile.mktemp(suffix=".cg")
env = {"AIL_THREADS": "1", "AIL_GC_GOAL_MB": "32", "AIL_GC_GROWTH": "100", "PATH": "/usr/bin:/bin"}
subprocess.run(["setarch", "-R", "valgrind", "--tool=callgrind", "--dump-instr=yes", "--compress-pos=no",
                "--compress-strings=no", "--callgrind-out-file=" + out, exe] + args,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)
cnt = collections.Counter()
after_call = False
for line in open(out):
    if line.startswith("calls="):
        after_call = True
        continue
    m = re.match(r"0x([0-9a-f]+) (\d+) (\d+)", line)
    if m:
        if after_call:
            after_call = False
            continue
        cnt[int(m.group(1), 16)] += int(m.group(3))
os.remove(out)
dis = subprocess.run(["objdump", "-d", "--no-show-raw-insn", exe], capture_output=True, text=True).stdout
nops = set()
for line in dis.splitlines():
    m = re.match(r"\s*([0-9a-f]+):\s+(.*)", line)
    if m and re.match(r"((data16|cs|ds) )*(nopw|nopl|nop\b|xchg\s+%ax,%ax)", m.group(2)):
        nops.add(int(m.group(1), 16))
total = sum(cnt.values())
n = sum(c for a, c in cnt.items() if a in nops)
print(f"{os.path.basename(exe):14s} instr {total / 1e6:9.1f}M  nop {n / 1e6:8.1f}M  {100 * n / max(total, 1):5.2f}%")
