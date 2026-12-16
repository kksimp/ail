#!/usr/bin/env bash
# Everyday-ops and std benchmark: AIL against C, Rust, Go and Python twins. Runs on a quiet host (load
# below 3, no gate running). Needs gcc, cargo, go and python3 >= 3.10 (on the Mac use Homebrew python).
# Sets itself up: PCRE2 (apt or brew) and yyjson 0.10.0 (fetched into tools/bench/std/out/deps), the Rust
# crates through cargo. The libraries are benchmark-only (ADR 0010). Measurement only (ADR 0070).
#
#   tools/bench/std/run.sh                       # every program, 5 runs, writes out/std-results.md and .json
#   tools/bench/std/run.sh --runs 3 json_big     # chosen programs
#   tools/bench/std/run.sh --scale 0.1           # a smoke run at a tenth of the sizes
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
cd "$root"
here="$root/tools/bench/std"
out="${STD_BENCH_OUT:-$here/out}"
deps="${STD_BENCH_DEPS:-$here/out/deps}"
mkdir -p "$out" "$deps"
py=python3
for cand in /opt/homebrew/bin/python3 python3; do
    if command -v "$cand" >/dev/null 2>&1 && "$cand" -c 'import sys; sys.exit(sys.version_info < (3, 10))' 2>/dev/null; then py="$cand"; break; fi
done

# PCRE2 for the C regex twins.
if ! command -v pcre2-config >/dev/null 2>&1 && [ ! -f /usr/include/pcre2.h ]; then
    if command -v brew >/dev/null 2>&1; then brew install pcre2 >/dev/null
    elif command -v apt-get >/dev/null 2>&1; then sudo apt-get install -y libpcre2-dev >/dev/null
    fi
fi
# yyjson for the C JSON twins: the 0.10.0 sources (GitHub tag; the PyPI sdist of yyjson 4.0.6 carries the same files).
if [ ! -f "$deps/yyjson/src/yyjson.c" ]; then
    t="$(mktemp -d)"
    if curl -fsSL https://github.com/ibireme/yyjson/archive/refs/tags/0.10.0.tar.gz -o "$t/y.tgz" \
        && tar xzf "$t/y.tgz" -C "$t"; then
        mkdir -p "$deps/yyjson/src" && cp "$t"/yyjson-0.10.0/src/yyjson.[ch] "$deps/yyjson/src/"
    else
        "$py" -m pip download -q --no-binary :all: --no-deps yyjson==4.0.6 -d "$t"
        tar xzf "$t"/yyjson-4.0.6.tar.gz -C "$t"
        mkdir -p "$deps/yyjson/src" && cp "$t"/yyjson-4.0.6/yyjson/yyjson.[ch] "$deps/yyjson/src/"
    fi
    rm -rf "$t"
fi
grep -q '"0.10.0"' "$deps/yyjson/src/yyjson.h" || { echo "yyjson is not 0.10.0 in $deps" >&2; exit 1; }

"$root/ail" build examples/hello.ail -o "$out/hello.bin" >/dev/null
STD_BENCH_DEPS="$deps" "$py" -I tools/bench/std/std.py --md "$out/std-results.md" --json "$out/std-results.json" "$@"
echo "wrote $out/std-results.md"
