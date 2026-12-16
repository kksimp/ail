#!/usr/bin/env bash
# Callgrind top functions of the AIL side of one tools/bench/std program (single thread), for the red
# rows of the table. Needs valgrind. Uses the same input std.py generates.
#
#   tools/bench/std/profile.sh json_big            # top 10, at a tenth of the size
#   tools/bench/std/profile.sh json_big 20 0.05    # top 20, at a twentieth
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
cd "$root"
name="$1"; top="${2:-10}"; scale="${3:-0.1}"
here=tools/bench/std
out="${STD_BENCH_OUT:-$here/out}/profile"
mkdir -p "$out"
args=$(python3 -I - "$name" "$scale" <<'PY'
import importlib.util, os, sys
spec = importlib.util.spec_from_file_location("std", "tools/bench/std/std.py")
m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
name, scale = sys.argv[1], float(sys.argv[2])
a = m.sized(name, scale)
d = m.data_path(name, scale, os.path.join(m.HERE, "out", "data"))
print(" ".join(a + ([d] if d else [])))
PY
)
./ail build "$here/programs/$name.ail" -o "$out/$name" >/dev/null
AIL_THREADS=1 valgrind --tool=callgrind --callgrind-out-file="$out/$name.cg" "$out/$name" $args >/dev/null 2>"$out/$name.vg"
callgrind_annotate "$out/$name.cg" 2>/dev/null | awk -v top="$top" '
    /PROGRAM TOTALS/ { print }
    /file:function/ { on = 1; getline; next }
    on && NF && n < top { sub(/ \[.*\]$/, ""); print; n++ }'
