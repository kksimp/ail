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
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$root"
usage="usage: tools/release/seed.sh TAG [--upload] [--voltare] [--platforms LIST | --add-platforms LIST]"
tag="${1:?$usage}"
shift
upload=""; voltare=""; plat=""; addplat=""
while [ $# -gt 0 ]; do
    case "$1" in
        --upload) upload=--upload ;;
        --voltare) voltare=1 ;;
        --platforms) plat="${2:?$usage}"; shift ;;
        --add-platforms) addplat="${2:?$usage}"; shift ;;
        *) echo "seed: unknown option $1" >&2; exit 2 ;;
    esac
    shift
done
[ -z "$plat" ] || [ -z "$addplat" ] || { echo "seed: --platforms and --add-platforms don't combine" >&2; exit 2; }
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
out="$(mktemp -d)"
echo "seed: self-host fixed point ..." >&2
ONLY=none tools/self-host/run.sh "$out/sh" >&2 || { echo "seed: the fixed point isn't reached; no seeds built" >&2; exit 1; }
stage2="$out/sh/stage2"
sums="$out/seeds.sha256"; : > "$sums"
for target in $targets; do
    case "$target" in x86_64-windows) name="ail-seed-x86_64-windows.exe" ;; *) name="ail-seed-$target" ;; esac
    echo "seed: building $name ..." >&2
    "$stage2" build compiler/main.ail compiler/rt/native "$target" 0 0 std > "$out/$name.hex"
    perl -ne 'chomp; print pack("H*", $_)' < "$out/$name.hex" > "$out/$name"
    chmod +x "$out/$name"
    if command -v sha256sum >/dev/null 2>&1; then sum="$(sha256sum "$out/$name" | cut -d' ' -f1)"
    else sum="$(shasum -a 256 "$out/$name" | cut -d' ' -f1)"; fi
    echo "$sum  $name" >> "$sums"
done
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
