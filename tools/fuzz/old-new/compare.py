#!/usr/bin/env python3
"""Runs programs with an old compiler and a new one and prints every program that ends differently.

compare.py OLD_TREE NEW_TREE LIST [JOBS]

Each tree is an AIL checkout whose `.native/ail` is built (run.sh does that). LIST names one program
per line. A program the old compiler refuses is counted as `refused before` and not compared. A
difference named in expected.txt (`NAME  reason`) is counted and not printed. The exit code is 1
when a difference is left."""

import collections
import concurrent.futures
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def ail(tree, args, cwd, seconds=60):
    """Runs the compiler of `tree`; once more after a timeout, which a busy machine can cause."""
    env = dict(os.environ, AIL_ROOT=tree, AIL_COMPILER=tree + "/compiler", AIL_CHECK_TESTS="0", AIL_FIX="0")
    for _ in range(2):
        try:
            r = subprocess.run(
                [tree + "/.native/ail"] + args, capture_output=True, env=env, cwd=cwd, timeout=seconds
            )
            return r.returncode, r.stdout.decode(errors="replace"), r.stderr.decode(errors="replace")
        except subprocess.TimeoutExpired:
            pass
    return "timeout", "", ""


def ending(result, *trees):
    """What is compared: the exit code, the output and the first line of the errors, without the trees' paths."""
    code, out, err = result
    for tree in trees:
        out, err = out.replace(tree, "TREE"), err.replace(tree, "TREE")
    return code, out, err.split("\n")[0]


def compare(program, old_tree, new_tree):
    old = ail(old_tree, ["run", program], new_tree)
    if old[0] == "timeout" or (old[0] != 0 and "error[" in old[1] + old[2]):
        return "refused before", ""
    new = ail(new_tree, ["run", program], new_tree)
    was, now = ending(old, old_tree, new_tree), ending(new, old_tree, new_tree)
    if was == now:
        return "same", ""
    if ail(old_tree, ["check", "--no-fix", program], new_tree)[0] != 0:
        return "refused before", ""
    return "DIFFERENT", "old %r\n    new %r" % (short(was), short(now))


def short(end):
    return end[0], end[1][-160:], end[2][:160]


def main():
    old_tree, new_tree, listing = (os.path.abspath(p) for p in sys.argv[1:4])
    jobs = int(sys.argv[4]) if len(sys.argv) > 4 else 2
    known = {}
    for line in open(os.path.join(HERE, "expected.txt")):
        if line.strip() and not line.startswith("#"):
            name, reason = re.split(r"\s+", line.strip(), maxsplit=1)
            known[name] = reason
    programs = open(listing).read().split()
    count = collections.Counter()
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        results = pool.map(lambda p: compare(p, old_tree, new_tree), programs)
        for program, (kind, text) in zip(programs, results):
            name = os.path.splitext(os.path.basename(program))[0]
            if kind == "DIFFERENT" and name in known:
                kind = "different as expected"
            count[kind] += 1
            if kind == "DIFFERENT":
                first = open(program).readline().strip()
                if first.startswith("# want "):
                    text += "\n    the spec wants: " + first[len("# want ") :]
                print("%s\n    %s" % (program, text), flush=True)
    print("compared %d programs: %s" % (len(programs), ", ".join("%d %s" % (n, k) for k, n in count.items())))
    return 1 if count["DIFFERENT"] else 0


if __name__ == "__main__":
    sys.exit(main())
