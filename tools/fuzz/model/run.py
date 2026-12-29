#!/usr/bin/env python3
"""The model fuzz (ADR 1768): random AIL programs, each compared with what a model in Python says it prints.

  python3 tools/fuzz/model/run.py [COUNT [SEED [OUTDIR]]] [--ail CMD] [--functions N] [--statements N] [--seconds N]

Program k comes from seed SEED + k. For each one:
  fuzz.model.1  `ail check` accepts it;
  fuzz.model.2  `ail build` builds it;
  fuzz.model.3  it ends with status 0 and prints what the model says, line for line.
The expected lines never come from AIL. A program that fails is kept in OUTDIR as seed-K.ail with the lines
wanted beside it, and the command that makes it again is printed. The run is red when it is not done after
--seconds, so it can never hold up a gate. The last line is `MODELFUZZ GREEN` or
`MODELFUZZ RED (n failures)`; the status is 0 only for green.
"""

import argparse
import os
import random
import subprocess
import sys
import tempfile
import time

from machine import Frame, World
from program import Program
from values import TooLong


def expected(program):
    """The lines the program prints, or None when it runs too long to be a test."""
    world = World()
    try:
        program.main.run(Frame(world, {}))
    except (TooLong, RecursionError):
        return None
    return "\n".join(world.out).split("\n")


def run(command, seconds):
    try:
        r = subprocess.run(command, capture_output=True, timeout=seconds)
    except subprocess.TimeoutExpired:
        return 124, "", f"did not end in {seconds} s"
    return r.returncode, r.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), r.stderr.decode("utf-8", "replace")


def first_lines(text, n=6):
    return "\n".join(text.strip().split("\n")[:n])


def fault(ail, source, wanted, work):
    """What is wrong with this program, as (rule, words), or None."""
    path = os.path.join(work, "a.ail")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(source)
    status, out, err = run([*ail, "check", "--no-fix", path], 60)
    if status != 0:
        return "fuzz.model.1", first_lines(out + err)
    exe = os.path.join(work, "a.exe" if os.name == "nt" else "a")
    status, out, err = run([*ail, "build", path, "-o", exe], 120)
    if status != 0:
        return "fuzz.model.2", first_lines(out + err)
    status, out, err = run([exe], 30)
    got = out.split("\n")[:-1]
    for i in range(max(len(got), len(wanted))):
        a = got[i] if i < len(got) else "(no more lines)"
        b = wanted[i] if i < len(wanted) else "(no more lines)"
        if a != b:
            return "fuzz.model.3", f"line {i + 1}, status {status}\n  got  {a[:600]}\n  want {b[:600]}\n{first_lines(err)}"
    if status != 0:
        return "fuzz.model.3", f"status {status}\n{first_lines(err)}"
    return None


def main():
    p = argparse.ArgumentParser()
    p.add_argument("count", nargs="?", type=int, default=40)
    p.add_argument("seed", nargs="?", type=int, default=1)
    p.add_argument("out", nargs="?", default="modelfuzz-failures")
    # On Windows `ail` without `.exe` is the shell script; Git's `sh` runs it, as the other suites do.
    p.add_argument("--ail", default="sh ./ail" if os.name == "nt" else "./ail", help="the compiler to test")
    p.add_argument("--functions", type=int, default=7)
    p.add_argument("--statements", type=int, default=5)
    p.add_argument("--seconds", type=int, default=900, help="stop, and fail, after this long")
    a = p.parse_args()
    red = skipped = 0
    end = time.monotonic() + a.seconds
    with tempfile.TemporaryDirectory(prefix="ail-modelfuzz-") as work:
        for seed in range(a.seed, a.seed + a.count):
            if time.monotonic() > end:
                red += 1
                print(f"FAIL not done after {a.seconds} s: stopped before seed {seed}")
                break
            program = Program(random.Random(seed), a.functions, a.statements)
            wanted = expected(program)
            if wanted is None:
                skipped += 1
                continue
            found = fault(a.ail.split(), program.text, wanted, work)
            if not found:
                continue
            red += 1
            os.makedirs(a.out, exist_ok=True)
            kept = os.path.join(a.out, f"seed-{seed}")
            for suffix, text in ((".ail", program.text), (".want", "\n".join(wanted) + "\n")):
                with open(kept + suffix, "w", encoding="utf-8", newline="\n") as f:
                    f.write(text)
            print(f"FAIL {found[0]} seed {seed}, kept in {kept}.ail\n{found[1]}")
            print(f"again: python3 tools/fuzz/model/run.py 1 {seed} --functions {a.functions} --statements {a.statements}",
                  flush=True)
    print(f"modelfuzz: {a.count} programs from seed {a.seed}, {skipped} too long to run")
    print("MODELFUZZ GREEN" if red == 0 else f"MODELFUZZ RED ({red} failures)")
    sys.exit(1 if red else 0)


if __name__ == "__main__":
    main()
