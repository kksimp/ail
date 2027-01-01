#!/usr/bin/env bash
# Build and publish the native `ail` seeds (ADR 0855). The designer runs this
# on the Mac; nothing publishes automatically.
#   tools/release/seed.sh TAG [--upload] [--voltare] [--platforms LIST]
#   tools/release/seed.sh TAG --add-platforms LIST [--voltare]
# Checks the self-host fixed point (tools/self-host/run.sh), builds the native
# CLI (compiler/main.ail) with the stage-2 compiler for each target, writes
# tools/release/seeds.sha256 and SEED_TAG, and with --upload makes the
# release TAG on kksimp/ail with `gh` (it has the repository's visibility). The tag
# is made at the commit the seeds were built from (HEAD, which must be pushed) and
# the release is not marked Latest, so it never replaces the version release.
# --voltare also publishes the seeds to seeds.voltare.us (seed-publish.sh; the standing approval covers
# main's seeds, not tagged releases). Commit the two files afterwards, through the integrator.
# Two-part publish (ADR 1210, amended 2026-11-29): LIST is comma-separated names from macos, linux (both Linux
# targets), windows, or a full target name (aarch64-macos, x86_64-linux, aarch64-linux, x86_64-windows).
#   --platforms macos,linux     builds and publishes only those (a partial tag: manifest "complete":false, latest.json
#                               untouched). seeds.sha256 and SEED_TAG in the tree are NOT written (a pin must name all four
#                               hashes); the partial hashes are in the output directory. No --upload.
#   --add-platforms windows     later, from the SAME commit (HEAD must be the tag's commit): builds only those and adds them
#                               to the published tag (seed-publish.sh --add: existing assets are re-verified and never
#                               replaced). When the tag is then complete, writes the full tools/release/seeds.sha256 and
#                               SEED_TAG (merged from the mirror) for the pin commit, and latest.json moves.
# Speed (2026-12-04): the self-host check stops after stage 2 when stage 1 == stage 2 (SHORT=1, a deterministic
# compiler that reproduced itself writes the same stage 3), the targets build N at a time with SEED_JOBS=N (default 1:
# a compiler build takes several GB, and 4 at once ran out of memory on a 16 GB host; Evas-PC's 32 GB takes 4),
# and each step prints its elapsed time. --expect FILE (a seeds.sha256 from another host, which builds the same
# bytes) refuses to publish unless every built seed matches it.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$root"
usage="usage: tools/release/seed.sh TAG [--upload] [--voltare] [--expect FILE] [--platforms LIST | --add-platforms LIST]"
tag="${1:?$usage}"
shift
upload=""; voltare=""; plat=""; addplat=""; expect=""
while [ $# -gt 0 ]; do
    case "$1" in
        --upload) upload=--upload ;;
        --voltare) voltare=1 ;;
        --platforms) plat="${2:?$usage}"; shift ;;
        --add-platforms) addplat="${2:?$usage}"; shift ;;
        --expect) expect="${2:?$usage}"; shift ;;
        *) echo "seed: unknown option $1" >&2; exit 2 ;;
    esac
    shift
done
[ -z "$plat" ] || [ -z "$addplat" ] || { echo "seed: --platforms and --add-platforms don't combine" >&2; exit 2; }
case "$tag$upload" in v*--upload) echo "seed: --upload makes a GitHub release of its own; a release's seed goes up with --voltare, and its files next to the packages (ADR 1904)" >&2; exit 2 ;; esac
all="aarch64-macos x86_64-linux aarch64-linux x86_64-windows"
# want LIST: the targets named, in canonical order.
want() {
    local out="" w t
    for w in $(printf '%s' "$1" | tr ',' ' '); do
        case "$w" in
            macos) t="aarch64-macos" ;; linux) t="x86_64-linux aarch64-linux" ;; windows) t="x86_64-windows" ;;
            aarch64-macos | x86_64-linux | aarch64-linux | x86_64-windows) t="$w" ;;
            *) echo "seed: unknown platform '$w' (macos, linux, windows, or a full target name)" >&2; return 2 ;;
        esac
        out="$out $t"
    done
    for t in $all; do case " $out " in *" $t "*) printf '%s ' "$t" ;; esac; done
}
targets="$all"; partial=""
if [ -n "$plat$addplat" ]; then
    targets="$(want "$plat$addplat")" || exit 2
    [ -n "$targets" ] || { echo "seed: empty platform list" >&2; exit 2; }
    [ -n "$addplat" ] || [ "$(printf '%s' "$targets" | wc -w | tr -d ' ')" -lt 4 ] && partial=1 || true
fi
[ -z "$partial$addplat" ] || [ -z "$upload" ] || { echo "seed: --upload (the GitHub release) needs all four platforms in one run" >&2; exit 2; }
host="${SEED_HOST:-https://seeds.voltare.us}"
if [ -n "$addplat" ]; then
    # The new seeds must come from the commit the tag was built from; check before the long build.
    m="$(curl -fsSL "$host/ail/$tag/manifest.json" 2>/dev/null)" || { echo "seed: $tag isn't published on $host; cut it first with --platforms" >&2; exit 1; }
    case "$(printf '%s' "$m" | tr -d '\n')" in *"\"commit\":\"$(git rev-parse HEAD)\""*) ;; *) echo "seed: $tag was built from another commit than HEAD ($(git rev-parse --short HEAD)); check out the tag's commit" >&2; exit 1 ;; esac
fi
[ -z "$expect" ] || [ -f "$expect" ] || { echo "seed: --expect $expect: no such file" >&2; exit 2; }
out="$(mktemp -d)"
t0=$SECONDS
step() { echo "seed: [$((SECONDS - t0)) s] $*" >&2; }
sha() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
step "self-host fixed point ..."
SHORT=1 ONLY=none tools/self-host/run.sh "$out/sh" >&2 || { echo "seed: the fixed point isn't reached; no seeds built" >&2; exit 1; }
step "fixed point reached"
stage2="$out/sh/stage2"
sums="$out/seeds.sha256"; : > "$sums"
seed_name() { case "$1" in x86_64-windows) echo "ail-seed-x86_64-windows.exe" ;; *) echo "ail-seed-$1" ;; esac; }
build_one() { # target: build, unhex, and write NAME.sha256
    local name; name="$(seed_name "$1")"
    "$stage2" build compiler/main.ail compiler/rt/native "$1" 0 0 std > "$out/$name.hex" 2> "$out/$name.err" || return 1
    perl -ne 'chomp; print pack("H*", $_)' < "$out/$name.hex" > "$out/$name"
    chmod +x "$out/$name"
    echo "$(sha "$out/$name")  $name" > "$out/$name.sha256"
}
jobs_max="${SEED_JOBS:-1}"; pids=(); names=()
for target in $targets; do
    step "building $(seed_name "$target") ..."
    build_one "$target" & pids+=($!); names+=("$(seed_name "$target")")
    while [ "$(jobs -rp | wc -l | tr -d ' ')" -ge "$jobs_max" ]; do sleep 1; done
done
failed=""
for i in "${!pids[@]}"; do
    wait "${pids[$i]}" || { failed="$failed ${names[$i]}"; head -c 600 "$out/${names[$i]}.err" >&2; }
done
[ -z "$failed" ] || { echo "seed: the build of$failed failed; nothing published" >&2; exit 1; }
for name in "${names[@]}"; do cat "$out/$name.sha256" >> "$sums"; done
step "built ${#names[@]} seeds"
if [ -n "$expect" ]; then
    # Another host built the same commit: every seed must be byte-identical (the seeds are reproducible).
    while read -r sum name; do
        want="$(awk -v n="$name" '$2 == n {print $1}' "$expect")"
        [ -n "$want" ] || { echo "seed: --expect has no line for $name; nothing published" >&2; exit 1; }
        [ "$want" = "$sum" ] || { echo "seed: $name is $sum here but $want in $expect; nothing published" >&2; exit 1; }
    done < "$sums"
    step "every seed matches $expect"
fi
if [ -z "$partial" ]; then
    cp "$sums" tools/release/seeds.sha256
    echo "$tag" > tools/release/SEED_TAG
    cat tools/release/seeds.sha256 >&2
else
    echo "seed: partial build; tools/release/seeds.sha256 and SEED_TAG left alone. Hashes:" >&2
    cat "$sums" >&2
fi
if [ "$upload" = --upload ]; then
    gh release create "$tag" --repo kksimp/ail --target "$(git rev-parse HEAD)" --latest=false --title "Native ail seeds $tag" --notes "ADR 0855 seeds; verified by tools/release/seeds.sha256." \
        "$out"/ail-seed-aarch64-macos "$out"/ail-seed-x86_64-linux "$out"/ail-seed-aarch64-linux "$out"/ail-seed-x86_64-windows.exe
    echo "seed: binaries are in $out" >&2
    echo "seed: uploaded $tag. Commit tools/release/seeds.sha256 and SEED_TAG." >&2
fi
if [ -n "$voltare" ]; then
    if [ -n "$addplat" ]; then
        SEED_COMMIT="$(git rev-parse HEAD)" tools/release/seed-publish.sh --add "$tag" "$out"
        # A complete tag: the pin is the merged hash list the publisher verified against the mirror.
        if [ "$(wc -l < "$out/seeds.merged.sha256" | tr -d ' ')" = 4 ]; then
            cp "$out/seeds.merged.sha256" tools/release/seeds.sha256
            echo "$tag" > tools/release/SEED_TAG
            echo "seed: $tag is complete; wrote the full tools/release/seeds.sha256 and SEED_TAG for the pin commit" >&2
            cat tools/release/seeds.sha256 >&2
        else
            echo "seed: $tag still lacks a platform; no pin written" >&2
        fi
    else
        SEED_COMMIT="$(git rev-parse HEAD)" tools/release/seed-publish.sh ${partial:+--partial} "$tag" "$out"
    fi
    echo "seed: binaries are in $out" >&2
fi
[ -n "$upload$voltare" ] || echo "seed: built in $out; rerun with --upload or --voltare to publish" >&2
step "done"
