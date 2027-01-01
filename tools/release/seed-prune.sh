#!/usr/bin/env bash
# Delete dated seeds from seeds.voltare.us (the designer's OK, 2026-12-04). Dry run unless --delete. A release's own seed
# (v0.3.1) is never deleted (ADR 1904).
#   tools/release/seed-prune.sh [--delete] TAG...
# Refuses a tag that anything still needs: the pin in this checkout (tools/release/SEED_TAG), the tag latest.json
# names, the pin of a release (every v* git tag: fetch the tags first), a tag in KEEP_FILE (one tag a line: pins found in other repositories, branches and open pull requests), or a
# tag with a GitHub release (gh). For each tag it lists the objects under ail/TAG/; with --delete it deletes them and
# rebuilds index.json (seed-index.sh). Credentials as seed-publish.sh (env R2_*, else the Keychain).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
usage="usage: tools/release/seed-prune.sh [--delete] TAG..."
del=""
[ "${1:-}" = --delete ] && { del=1; shift; }
[ $# -gt 0 ] || { echo "$usage" >&2; exit 2; }
bucket="${R2_BUCKET:-voltare-seeds}"; host="${SEED_HOST:-https://seeds.voltare.us}"
kc() { security find-generic-password -s ail-seed-r2 -a "$1" -w 2>/dev/null || true; }
acct="${R2_ACCOUNT_ID:-$(kc account-id)}"; key="${R2_ACCESS_KEY_ID:-$(kc access-key-id)}"; secret="${R2_SECRET_ACCESS_KEY:-$(kc secret-access-key)}"
[ -n "$acct" ] && [ -n "$key" ] && [ -n "$secret" ] || { echo "seed-prune: no R2 credentials (tools/release/seed-credentials.sh)" >&2; exit 2; }
ep="${R2_ENDPOINT:-https://$acct.r2.cloudflarestorage.com}/$bucket"
s3() { curl -fsS --aws-sigv4 "aws:amz:auto:s3" --user "$key:$secret" "$@"; }
pinned="$(cat "$here/SEED_TAG")"
latest="$(curl -fsSL "$host/ail/latest.json" | tr -d '\n' | sed -E 's/.*"tag":"([^"]*)".*/\1/')"
[ -n "$latest" ] || { echo "seed-prune: can't read $host/ail/latest.json" >&2; exit 1; }
# A published release keeps building from its source: what its tag pins stays.
git -C "$here" rev-parse -q --verify refs/tags/v0.3.0 >/dev/null || { echo "seed-prune: this checkout lacks the release tags (git fetch --tags)" >&2; exit 2; }
released="$(for v in $(git -C "$here" tag -l 'v*'); do git -C "$here" show "$v:tools/release/SEED_TAG" 2>/dev/null | head -n 1 | sed "s/$/ $v/"; done)"
total=0
for tag in "$@"; do
    case "$tag" in seed-[0-9]*) ;; *) echo "seed-prune: '$tag' isn't a dated seed" >&2; exit 2 ;; esac
    case "$tag" in *[!A-Za-z0-9._-]*) echo "seed-prune: bad tag '$tag'" >&2; exit 2 ;; esac
    [ "$tag" != "$pinned" ] || { echo "seed-prune: $tag is the pin (SEED_TAG); refusing" >&2; exit 1; }
    [ "$tag" != "$latest" ] || { echo "seed-prune: $tag is latest.json's; refusing" >&2; exit 1; }
    v="$(printf '%s\n' "$released" | awk -v t="$tag" '$1 == t { printf "%s ", $2 }')"
    [ -z "$v" ] || { echo "seed-prune: $tag is the pin of ${v% }; refusing" >&2; exit 1; }
    if [ -n "${KEEP_FILE:-}" ] && grep -qx "$tag" "$KEEP_FILE"; then echo "seed-prune: $tag is in $KEEP_FILE; refusing" >&2; exit 1; fi
    if command -v gh >/dev/null 2>&1 && gh api "repos/kksimp/ail/releases/tags/$tag" >/dev/null 2>&1; then
        echo "seed-prune: $tag has a GitHub release; refusing" >&2; exit 1
    fi
done
for tag in "$@"; do
    keys="$(s3 "$ep?list-type=2&prefix=ail/$tag/" | grep -o '<Key>[^<]*</Key>' | sed 's#<Key>##;s#</Key>##')"
    [ -n "$keys" ] || { echo "seed-prune: $tag: nothing under ail/$tag/" >&2; continue; }
    for k in $keys; do
        case "$k" in "ail/$tag/"*) ;; *) echo "seed-prune: unexpected key $k; stopping" >&2; exit 1 ;; esac
        if [ -n "$del" ]; then s3 -X DELETE "$ep/$k" >/dev/null && echo "deleted $k"; else echo "would delete $k"; fi
        total=$((total + 1))
    done
done
if [ -n "$del" ]; then
    "$here/seed-index.sh"
    echo "seed-prune: deleted $total objects; index.json rebuilt" >&2
else
    echo "seed-prune: dry run, $total objects; rerun with --delete" >&2
fi
