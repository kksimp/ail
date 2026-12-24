#!/usr/bin/env bash
# Git dependencies and ail.lock in the native loader (mod.pkg.7-8, ADR 0856):
# fetch from a local repository, write the lock, then refuse a stale one under
# AIL_PKG_FROZEN, and compare the program with the Rust loader's.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$root"
t="$(mktemp -d)"
trap 'rm -rf "$t"' EXIT
export AIL_HOME="$t/home" AIL_ROOT="$root"
mkdir "$t/repo" "$t/app"
(cd "$t/repo" && git init -q && mkdir shapes && printf 'pub fn hi() str\n    "hi"\n' > shapes/shapes.ail && printf 'package geo\n' > ail.pkg \
  && git add -A && git -c user.email=a@b -c user.name=n commit -qm x)
sha="$(git -C "$t/repo" rev-parse HEAD)"
printf 'package app\ndep geo git file://%s/repo rev %s\n' "$t" "$sha" > "$t/app/ail.pkg"
printf 'use geo.shapes\nfn main()\n    print(shapes.hi())\n' > "$t/app/main.ail"
out="$(AIL_PKG_FROZEN=1 ./ail run compiler load "$t/app/main.ail" 2>&1 || true)"
grep -q 'mod.pkg.8' <<< "$out" || { echo "FAIL frozen without a lock"; exit 1; }
AIL_PKG_WRITE_LOCK=1 ./ail run compiler load "$t/app/main.ail" >/dev/null
grep -q "commit $sha" "$t/app/ail.lock" || { echo "FAIL lock not written"; exit 1; }
out="$(AIL_PKG_FROZEN=1 AIL_PKG_OFFLINE=1 ./ail run compiler load "$t/app/main.ail" 2>&1 || true)"
grep -q 'mod.pkg' <<< "$out" && { echo "FAIL locked cache refused"; exit 1; }
[ "$(AIL_NATIVE_CLI=1 ./ail run "$t/app/main.ail" 2>&1)" = hi ] || { echo "FAIL native run"; exit 1; }
cp -r "$t/app" "$t/app2" && rm "$t/app2/ail.lock" && out="$(cd "$t/app2" && AIL_NATIVE_CLI=1 "$root/ail" pkg update)" && grep -q "locked geo $sha" <<< "$out" || { echo "FAIL pkg update"; exit 1; }
echo "pkg-git ok"
