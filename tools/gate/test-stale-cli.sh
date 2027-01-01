#!/usr/bin/env bash
# Tests that `./ail` rebuilds its CLI exactly when the compiler or std sources are not the ones it was built from
# (`.native/ail.src`), and from its own compiler folder, with a stand-in seed, so it builds no compiler and takes about a second.
#   tools/gate/test-stale-cli.sh      from anywhere in the repository. The `docs` suite runs it.
# Prints one RED line per failure; the last line is `STALE-CLI GREEN` or `STALE-CLI RED (N)`.
set -u
cd "$(git rev-parse --show-toplevel)"
fails=0
red() { fails=$((fails+1)); echo "RED $1"; }
is() { [ "$2" = "$3" ] || red "$1: got \`$2\`, want \`$3\`"; }
t="$(mktemp -d)"; trap 'rm -rf "$t"' EXIT
mkdir -p "$t/compiler/mir" "$t/std" "$t/tools/release" "$t/.native"
cp ail "$t/ail"; echo seed-test > "$t/tools/release/SEED_TAG"; echo seed-test > "$t/.native/seed.tag"
# The stand-in seed "builds" a CLI that says which tree it was built from, and that builds stage 2 as a copy of itself.
cat > "$t/.native/seed" <<'SEED'
#!/bin/sh
echo x >> "$AIL_ROOT/.native/builds"
echo "${AIL_COMPILER:-unset} ${AIL_INSTRUMENT:-plain} ${AIL_MAX_MEMORY_MB:-free}" > "$AIL_ROOT/.native/build-env"
[ -z "${STALE_TEST_DURING:-}" ] || echo "$STALE_TEST_DURING" > "$AIL_ROOT/compiler/mark.ail"
{
    echo '#!/bin/sh'
    echo 'if [ "$1" = build ] && [ "$3" = -o ]; then cp "$0" "$4"; exit 0; fi'
    echo "echo built-from $(cat "$AIL_ROOT/compiler/mark.ail") $(cat "$AIL_ROOT/std/lib.ail")"
} > "$4"
chmod +x "$4"
SEED
chmod +x "$t/.native/seed"
echo main > "$t/compiler/main.ail"; echo A > "$t/compiler/mark.ail"; echo extra > "$t/compiler/mir/extra.ail"; echo S1 > "$t/std/lib.ail"
run() { (cd "$t" && env -u AIL_NATIVE_FRESH -u AIL_USE_SEED "$@" ./ail fmt x 2>&1); }
builds() { wc -l < "$t/.native/builds" | tr -d ' '; }
old() { touch -t 200001010000 "$@"; }

is "first start builds" "$(run)" "built-from A S1"; is "one build" "$(builds)" 1
is "nothing changed" "$(run)" "built-from A S1"; is "no second build" "$(builds)" 1
# Another tree's file with a time older than the CLI: file times would call the CLI fresh.
echo B > "$t/compiler/mark.ail"; old "$t/compiler/mark.ail"
is "changed source, old time" "$(run)" "built-from B S1"; is "rebuilt for it" "$(builds)" 2
echo S2 > "$t/std/lib.ail"; old "$t/std/lib.ail"
is "changed std, old time" "$(run)" "built-from B S2"; is "rebuilt for std" "$(builds)" 3
# A file that is gone, and one that moved, leave nothing newer than the CLI.
rm "$t/compiler/mir/extra.ail"
run > /dev/null; is "a deleted file rebuilds" "$(builds)" 4
echo extra > "$t/compiler/mir/extra.ail"; old "$t/compiler/mir/extra.ail"; run > /dev/null; is "a new old file rebuilds" "$(builds)" 5
mv "$t/compiler/mir/extra.ail" "$t/compiler/mir/moved.ail"; run > /dev/null; is "a renamed file rebuilds" "$(builds)" 6
# Back to the first tree: the same contents as an earlier build are still not this CLI's.
echo A > "$t/compiler/mark.ail"; old "$t/compiler/mark.ail"
is "switched back" "$(run)" "built-from A S2"; is "rebuilt on the way back" "$(builds)" 7
# The tree changes while the CLI builds: the CLI is newer than every file, and is rebuilt at the next start.
echo C > "$t/compiler/mark.ail"
is "built while the tree moved" "$(run STALE_TEST_DURING=D)" "built-from D S2"; is "that was one build" "$(builds)" 8
is "next start sees the moved tree" "$(run)" "built-from D S2"; is "and rebuilds once" "$(builds)" 9
is "then it is settled" "$(run)" "built-from D S2"; is "no more builds" "$(builds)" 9
# AIL_NATIVE_FRESH=1 skips the checksum (the gate's promise that nothing changed).
echo E > "$t/compiler/mark.ail"
is "FRESH skips the check" "$(cd "$t" && AIL_NATIVE_FRESH=1 ./ail fmt x 2>&1)" "built-from D S2"; is "FRESH built nothing" "$(builds)" 9
is "without FRESH it is seen" "$(run)" "built-from E S2"; is "one more build" "$(builds)" 10
# A CLI from before the checksum existed: file times decide once, then it has a checksum.
rm "$t/.native/ail.src"; touch "$t/.native/ail"
is "no checksum, nothing newer" "$(run)" "built-from E S2"; is "kept" "$(builds)" 10
[ -s "$t/.native/ail.src" ] || red "a kept CLI gets its checksum"
rm "$t/.native/ail.src"; sleep 1; echo F > "$t/compiler/mark.ail"
is "no checksum, a newer file" "$(run)" "built-from F S2"; is "rebuilt" "$(builds)" 11
# Another checkout's compiler folder in the environment, and settings meant for the program: the CLI's own build sees neither.
echo G > "$t/compiler/mark.ail"
is "another checkout's AIL_COMPILER" "$(run AIL_ROOT=/elsewhere AIL_COMPILER=/elsewhere/compiler AIL_INSTRUMENT=trace AIL_MAX_MEMORY_MB=1)" "built-from G S2"
is "the build's environment" "$(cat "$t/.native/build-env")" "$(cd -P "$t" && pwd)/compiler plain free" # -P as in `ail`: a Mac's temporary folder is behind a link
if [ "$fails" = 0 ]; then echo "STALE-CLI GREEN"; else echo "STALE-CLI RED ($fails)"; fi
[ "$fails" = 0 ]
