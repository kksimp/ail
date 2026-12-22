#!/usr/bin/env bash
# One batched check of the Lyric Studio fixes. From the repository root: bash tools/job/run.sh
# Builds this tree's CLI, checks format and the compiler, runs only the touched cases, builds the
# two hosts of this machine. Prints failures, a fmt patch if one is needed, and a last line JOB GREEN or JOB RED (N).
set -u
cd "$(git rev-parse --show-toplevel)"
export AIL_FIX=0 AIL_CHECK_TESTS=0
fails=0
red() { fails=$((fails+1)); echo "RED $1"; }
t="$(mktemp -d)"; trap 'rm -rf "$t"' EXIT
./ail help >"$t/build" 2>&1 || { echo "RED the CLI does not build"; tail -60 "$t/build"; echo "JOB RED (build)"; exit 1; }
files=$(git diff --name-only --diff-filter=AM origin/main HEAD | grep '\.ail$')
src=$(echo "$files" | grep -v '^tests/')
# shellcheck disable=SC2086
./ail fmt $src >/dev/null 2>&1 || red "fmt fails"
if ! git diff --quiet; then red "fmt: patch below"; git diff; git checkout -q .; fi
./ail check compiler >"$t/c" 2>&1 || { red "check compiler"; tail -40 "$t/c"; }
for f in $(echo "$src" | grep '^std/'); do ./ail check "$f" >"$t/c" 2>&1 || { red "check $f"; tail -20 "$t/c"; }; done
host=""
case "$(uname -s)" in
Darwin) tools/app-host/macos/run.sh >"$t/h" 2>&1 || { red "macOS app host"; tail -40 "$t/h"; }
    tools/audio-host/macos/run.sh >"$t/h" 2>&1 || { red "macOS audio host"; tail -40 "$t/h"; }
    host=tools/audio-host/macos/build/ail-audio-host
    printf 'open_stream 48000 2\nclock\nclose_stream\n' | "$host" ;;   # the real output's delay, silent
Linux) tools/app-host/linux/run.sh >"$t/h" 2>&1 || { red "Linux app host"; tail -40 "$t/h"; }
    tools/audio-host/linux/run.sh --test >"$t/h" 2>&1 || { red "Linux audio host"; tail -40 "$t/h"; }
    tail -1 "$t/h" ;;
esac
cases="$(echo "$files" | grep '^tests/cases/') tests/cases/attr_allow_wildcard.ail tests/cases/wildcard_warning.ail tests/cases/match_nested_errors.ail tests/cases/std_kit_calls.ail tests/cases/std_kit_editor.ail tests/cases/std_audio_input.ail tests/cases/std_proc_opts_start.ail"
for f in $cases; do
    b="${f%.ail}"
    if [ -f "$b.out" ]; then
        ./ail run "$f" >"$t/o" 2>"$t/e"; s=$?
        cmp -s "$t/o" "$b.out" && [ $s = 0 ] || { red "$f (exit $s)"; diff "$b.out" "$t/o" | head -20; tail -20 "$t/e"; }
    elif [ -f "$b.rules" ]; then
        ./ail check --json "$f" >/dev/null 2>"$t/e"
        sed -n 's/.*"rule":"\([^"]*\)".*/\1/p' "$t/e" >"$t/o"
        cmp -s "$t/o" "$b.rules" || { red "$f rules"; diff "$b.rules" "$t/o"; cat "$t/e"; }
    elif [ -f "$b.trap" ]; then
        ./ail run "$f" >/dev/null 2>"$t/e" && red "$f did not trap"
        grep -qF "$(head -1 "$b.trap")" "$t/e" || { red "$f trap"; tail -20 "$t/e"; }
    fi
done
# #2868: the fix adds one `_` arm, and the fixed program checks.
cp tests/cases/match_growing_missing.ail "$t/m.ail"
./ail fix "$t/m.ail" >"$t/e" 2>&1; tail -4 "$t/m.ail" | head -2; ./ail check "$t/m.ail" 2>&1 | tail -4
# #2865: an empty path under --allow.
printf 'use std.fs\n\nfn main()\n    names := fs.list_dir("") else err\n        print("failed {err.kind} {fs.exists("")}")\n        return\n    print(names.len())\n' >"$t/p.ail"
./ail run --allow fs.read=. "$t/p.ail" >"$t/o" 2>&1
grep -q 'failed .*NotFound false' "$t/o" || { red "#2865"; cat "$t/o"; }
[ $fails = 0 ] && echo "JOB GREEN" || echo "JOB RED ($fails)"
[ $fails = 0 ]
