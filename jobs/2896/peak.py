#!/usr/bin/env python3
"""peak.py OUT ERR CMD...: run CMD, stdout to OUT, stderr to ERR; print its wall time and peak resident + swapped
memory (Linux /proc, sampled every 20 ms), and the peak between the `build:` lines of AIL_BUILD_STATS=1."""
import subprocess, sys, threading, time

out, err, cmd = sys.argv[1], sys.argv[2], sys.argv[3:]
t0 = time.time()
peak = 0
phase_peak = 0
rows = []
lock = threading.Lock()


def held(pid):
    kb = 0
    try:
        for line in open(f"/proc/{pid}/status"):
            if line.startswith(("VmRSS:", "VmSwap:")):
                kb += int(line.split()[1])
    except (OSError, ValueError):
        pass
    return kb


with open(out, "wb") as fo, open(err, "w", buffering=1) as fe:
    p = subprocess.Popen(cmd, stdout=fo, stderr=subprocess.PIPE, text=True)

    def read():
        global phase_peak
        for line in p.stderr:
            fe.write(line)
            if line.startswith("build:"):
                with lock:
                    rows.append((time.time() - t0, phase_peak, line.strip()))
                    phase_peak = 0

    th = threading.Thread(target=read)
    th.start()
    while p.poll() is None:
        kb = held(p.pid)
        with lock:
            peak = max(peak, kb)
            phase_peak = max(phase_peak, kb)
        time.sleep(0.02)
    th.join()
for t, kb, line in rows:
    print(f"  {t:7.1f} s  peak {kb / 1048576:5.2f} GB  {line}")
print(f"wall {time.time() - t0:.1f} s, peak {peak / 1048576:.2f} GB, exit {p.returncode}")
sys.exit(p.returncode)
