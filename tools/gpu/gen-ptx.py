#!/usr/bin/env python3
"""Write compiler/ptx/ptx.ail from std/gpu/ptx.ail (std.gpu.58, ADR 1494).

The SPIR-V to PTX translator is written once, as the std module `std.gpu.ptx`. The compiler
needs it too, to append the PTX of an offloaded loop's kernel for the CUDA host (std.gpu.60),
and the compiler imports no std module, so this copies the file into the compiler module `ptx`.
Edit std/gpu/ptx.ail, never the copy.

    python3 tools/gpu/gen-ptx.py          write the copy
    python3 tools/gpu/gen-ptx.py --check  exit 1 when the copy is stale
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "std", "gpu", "ptx.ail")
OUT = os.path.join(ROOT, "compiler", "ptx", "ptx.ail")
HEAD = "## Generated from std/gpu/ptx.ail by tools/gpu/gen-ptx.py; edit that file and run the script.\n"


def main():
    with open(SRC, encoding="utf-8") as f:
        want = HEAD + f.read()
    if "--check" in sys.argv[1:]:
        try:
            with open(OUT, encoding="utf-8") as f:
                have = f.read()
        except OSError:
            have = ""
        if have != want:
            print("compiler/ptx/ptx.ail is stale: run python3 tools/gpu/gen-ptx.py")
            return 1
        return 0
    with open(OUT, "w", encoding="utf-8") as f:
        f.write(want)
    return 0


if __name__ == "__main__":
    sys.exit(main())
