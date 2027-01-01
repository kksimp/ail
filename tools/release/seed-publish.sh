#!/usr/bin/env bash
# Publish built seeds to seeds.voltare.us (a Cloudflare R2 bucket) and write the manifest.
#   tools/release/seed-publish.sh [--partial] TAG DIR       publish a new tag
#   tools/release/seed-publish.sh --add TAG DIR             add platforms to a tag that is already published
# TAG is a release's own, like v0.3.1, or seed-YYYY.MM.DD[a-z] for a seed between two releases (ADR 1904).
# DIR holds the ail-seed-* files and the seeds.sha256 that tools/release/seed.sh built. A new tag uploads
#   ail/TAG/<asset>, ail/TAG/seeds.sha256, ail/TAG/manifest.json   (a tag's assets are immutable)
#   ail/latest.json                                                 (a pointer for people; ./ail never reads it)
#   ail/index.json                                                  (every tag's manifest, rebuilt by seed-index.sh; the download page reads it)
# Two-part publish (ADR 1210, amended 2026-11-29): the four platforms are ail-seed-aarch64-macos, -x86_64-linux,
# -aarch64-linux and -x86_64-windows.exe. A DIR with fewer than four needs --partial; the manifest then says
# "complete":false and latest.json is left alone. --add TAG DIR later uploads the missing assets from a DIR that holds
# only them (with their lines in its seeds.sha256), after these checks, in this order, before anything is written:
#   - TAG is published and its manifest says the same commit as SEED_COMMIT (the commit the new seeds were built from);
#   - every asset already published is downloaded from the host and matches its hash in the tag's seeds.sha256;
#   - no asset in DIR is already published (an existing asset is never replaced, even by the same bytes).
# Then it uploads each new asset and re-checks it as served, and only then rewrites ail/TAG/seeds.sha256 and manifest.json
# (the merged set, the only objects of a tag that ever change). If the merged set is all four platforms the manifest is
# "complete":true and latest.json moves to it; index.json is rebuilt either way. A failure before the manifest write
# leaves the tag exactly as it was.
# Trust comes from the hashes pinned in the repo (tools/release/seeds.sha256), not from this site.
# SKIP_LATEST=1 leaves latest.json alone (used when migrating older tags).
# Credentials: env R2_ACCOUNT_ID, R2_ACCESS_KEY_ID, R2_SECRET_ACCESS_KEY, else the Keychain
# (tools/release/seed-credentials.sh). Bucket, public host and S3 endpoint can be overridden for tests
# (R2_BUCKET, SEED_HOST, R2_ENDPOINT; tools/release/test-seed-publish.sh runs this against a local mock).
set -euo pipefail
here="$(dirname "${BASH_SOURCE[0]}")"
usage="usage: tools/release/seed-publish.sh [--partial | --add] TAG DIR"
mode=new
while [ $# -gt 0 ]; do case "$1" in --partial) mode=partial; shift ;; --add) mode=add; shift ;; -*) echo "seed-publish: unknown option $1" >&2; exit 2 ;; *) break ;; esac; done
tag="${1:?$usage}"; dir="${2:?$usage}"
bucket="${R2_BUCKET:-voltare-seeds}"; host="${SEED_HOST:-https://seeds.voltare.us}"
[[ "$tag" =~ ^(v[0-9]+\.[0-9]+\.[0-9]+|seed-[0-9][A-Za-z0-9._-]*)$ ]] || { echo "seed-publish: bad tag '$tag'; a release's is like v0.3.1, another seed's like seed-2027.01.15a" >&2; exit 2; }
platforms="ail-seed-aarch64-macos ail-seed-x86_64-linux ail-seed-aarch64-linux ail-seed-x86_64-windows.exe"
kc() { security find-generic-password -s ail-seed-r2 -a "$1" -w 2>/dev/null || true; }
acct="${R2_ACCOUNT_ID:-$(kc account-id)}"; key="${R2_ACCESS_KEY_ID:-$(kc access-key-id)}"; secret="${R2_SECRET_ACCESS_KEY:-$(kc secret-access-key)}"
[ -n "$acct" ] && [ -n "$key" ] && [ -n "$secret" ] || { echo "seed-publish: no R2 credentials (tools/release/seed-credentials.sh)" >&2; exit 2; }
ep="${R2_ENDPOINT:-https://$acct.r2.cloudflarestorage.com}/$bucket"
s3() { curl -fsS --aws-sigv4 "aws:amz:auto:s3" --user "$key:$secret" "$@"; }
sum256() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
die() { echo "seed-publish: $*" >&2; exit 1; }
[ -f "$dir/seeds.sha256" ] || die "no $dir/seeds.sha256"
# Every line of DIR's seeds.sha256 must be a known platform with a 64-hex hash and a file whose bytes match.
n=0
while read -r sum name; do
    case " $platforms " in *" $name "*) ;; *) die "unknown asset '$name' in $dir/seeds.sha256" ;; esac
    case "$sum" in *[!0-9a-f]* | "") die "bad hash for $name" ;; esac
    [ "${#sum}" = 64 ] || die "bad hash for $name"
    [ -f "$dir/$name" ] || die "missing $dir/$name"
    [ "$(sum256 "$dir/$name")" = "$sum" ] || die "$dir/$name doesn't match its hash in $dir/seeds.sha256"
    n=$((n + 1))
done < "$dir/seeds.sha256"
[ "$n" -gt 0 ] || die "$dir/seeds.sha256 is empty"
[ -z "$(awk '{print $2}' "$dir/seeds.sha256" | sort | uniq -d)" ] || die "duplicate asset in $dir/seeds.sha256"
commit="${SEED_COMMIT:-$(git -C "$here" rev-parse HEAD)}"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
exists() { s3 -I -o /dev/null "$ep/ail/$tag/$1" 2>/dev/null; }

# manifest FILE: reads $tmp/merged.sha256 (hash name, canonical order) and sizes from $tmp/size.NAME.
write_manifest() {
    complete=true
    for p in $platforms; do grep -q " $p\$" "$tmp/merged.sha256" || complete=false; done
    {
        printf '{"tag":"%s","commit":"%s","built":"%s","complete":%s,"seeds":[' "$tag" "$commit" "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$complete"
        sep=""
        while read -r sum name; do
            printf '%s{"name":"%s","sha256":"%s","size":%s}' "$sep" "$name" "$sum" "$(cat "$tmp/size.$name")"; sep=","
        done < "$tmp/merged.sha256"
        printf ']}\n'
    } > "$1"
}
# merge A B: lines of the files A then B ordered as $platforms.
merge() { for p in $platforms; do cat "$@" | awk -v p="$p" '$2 == p'; done > "$tmp/merged.sha256"; }
upload_check() {   # upload each asset named in $1 (a seeds.sha256) from $dir and check it as served
    while read -r sum name; do
        echo "seed-publish: uploading $name ..." >&2
        s3 -T "$dir/$name" -H "Content-Type: application/octet-stream" "$ep/ail/$tag/$name" >/dev/null
        got="$(curl -fsSL "$host/ail/$tag/$name" | { sha256sum 2>/dev/null || shasum -a 256; } | cut -d' ' -f1)"
        [ "$got" = "$sum" ] || die "$name served from $host doesn't match its hash; latest.json unchanged"
    done < "$1"
}
finish() {   # latest.json (only for a complete manifest) and the index
    if [ -n "${SKIP_LATEST:-}" ]; then echo "seed-publish: $tag is live at $host/ail/$tag/ (latest.json left alone)" >&2
    elif [ "$complete" = true ]; then
        s3 -T "$1" -H "Content-Type: application/json" -H "Cache-Control: max-age=60" "$ep/ail/latest.json" >/dev/null
        echo "seed-publish: $tag is live at $host/ail/$tag/ ($host/ail/latest.json points at it)" >&2
    else
        echo "seed-publish: $tag is live at $host/ail/$tag/ for the platforms in its manifest; latest.json left alone until all four are published (seed.sh $tag --add-platforms ...)" >&2
    fi
    "$here/seed-index.sh" || echo "seed-publish: $tag is published, but index.json was not rebuilt; run tools/release/seed-index.sh" >&2
}

if [ "$mode" = add ]; then
    curl -fsSL "$host/ail/$tag/manifest.json" > "$tmp/old.json" 2>/dev/null || die "$tag has no manifest on $host; publish it first (without --add)"
    curl -fsSL "$host/ail/$tag/seeds.sha256" > "$tmp/old.sha256" 2>/dev/null || die "$tag has no seeds.sha256 on $host"
    printf '%s' "$(tr -d '\n' < "$tmp/old.json")" | grep -q "\"commit\":\"$commit\"" || die "$tag was built from a different commit than $commit; the new seeds must come from the same commit"
    # Existing assets: as served, they must match the tag's own seeds.sha256.
    while read -r sum name; do
        curl -fsSL -o "$tmp/old.$name" "$host/ail/$tag/$name" || die "can't download published $name"
        [ "$(sum256 "$tmp/old.$name")" = "$sum" ] || die "published $name doesn't match $tag's seeds.sha256; not touching the tag"
        wc -c < "$tmp/old.$name" | tr -d ' ' > "$tmp/size.$name"; rm -f "$tmp/old.$name"
    done < "$tmp/old.sha256"
    while read -r sum name; do
        grep -q " $name\$" "$tmp/old.sha256" && die "$name is already published for $tag; assets are never replaced"
        wc -c < "$dir/$name" | tr -d ' ' > "$tmp/size.$name"
    done < "$dir/seeds.sha256"
    merge "$tmp/old.sha256" "$dir/seeds.sha256"
    [ "$(wc -l < "$tmp/merged.sha256" | tr -d ' ')" = "$(( $(wc -l < "$tmp/old.sha256") + n ))" ] || die "merge lost or duplicated a line"
    upload_check "$dir/seeds.sha256"
    write_manifest "$tmp/manifest.json"
    s3 -T "$tmp/merged.sha256" -H "Content-Type: text/plain" "$ep/ail/$tag/seeds.sha256" >/dev/null
    s3 -T "$tmp/manifest.json" -H "Content-Type: application/json" "$ep/ail/$tag/manifest.json" >/dev/null
    cp "$tmp/merged.sha256" "$dir/seeds.merged.sha256"
    echo "seed-publish: added $n asset(s) to $tag; merged hashes in $dir/seeds.merged.sha256" >&2
    finish "$tmp/manifest.json"
    exit 0
fi

if [ "$n" -lt 4 ] && [ "$mode" != partial ]; then die "only $n of 4 platforms in $dir/seeds.sha256; pass --partial to publish a subset"; fi
if exists seeds.sha256 || exists manifest.json; then die "$tag is already published; versions are immutable (use --add to add platforms)"; fi
cp "$dir/seeds.sha256" "$tmp/in.sha256"; merge "$tmp/in.sha256"
while read -r sum name; do wc -c < "$dir/$name" | tr -d ' ' > "$tmp/size.$name"; done < "$tmp/merged.sha256"
write_manifest "$dir/manifest.json"
upload_check "$tmp/merged.sha256"
s3 -T "$tmp/merged.sha256" -H "Content-Type: text/plain" "$ep/ail/$tag/seeds.sha256" >/dev/null
s3 -T "$dir/manifest.json" -H "Content-Type: application/json" "$ep/ail/$tag/manifest.json" >/dev/null
finish "$dir/manifest.json"
