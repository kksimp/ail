"""bench.py DIR N BIN...: interleaved user time; checks every binary prints what the first one does."""
import os
import resource
import statistics
import subprocess
import sys

work, rounds, names = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
times = {name: [] for name in names}
env = dict(os.environ, AIL_THREADS="1")
expected = None
for _ in range(rounds):
    for name in names:
        before = resource.getrusage(resource.RUSAGE_CHILDREN).ru_utime
        run = subprocess.run([os.path.join(work, name), "12000000"], capture_output=True, env=env, check=True)
        times[name].append(resource.getrusage(resource.RUSAGE_CHILDREN).ru_utime - before)
        if expected is None:
            expected = run.stdout
        if run.stdout != expected:
            sys.exit(f"{name}: output differs from {names[0]}")
base = statistics.median(times[names[0]])
for name in names:
    median = statistics.median(times[name])
    print(f"{name:8} median {median:.3f}  min {min(times[name]):.3f}  vs lzr {median / base:.3f}")
