#!/usr/bin/env bash
# Tests seed-publish.sh and seed-index.sh (the two-part publish, ADR 1210 amendment) against a local mock of the
# bucket: an in-memory S3 that also serves the objects over HTTP. No network, no credentials, no real seeds.
#   tools/release/test-seed-publish.sh        prints PASS or the first failing step
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
tmp="$(mktemp -d)"; pid=""
trap '[ -z "$pid" ] || kill "$pid" 2>/dev/null || true; rm -rf "$tmp"' EXIT
cat > "$tmp/mock.py" <<'PY'
import http.server, sys, urllib.parse
store = {}
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def _key(self): return urllib.parse.urlparse(self.path).path.split("/", 2)[2]   # drop /bucket
    def do_PUT(self):
        n = int(self.headers.get("Content-Length", 0)); store[self._key()] = self.rfile.read(n)
        self.send_response(200); self.send_header("Content-Length", "0"); self.end_headers()
    def _get(self, body):
        u = urllib.parse.urlparse(self.path)
        if "list-type" in u.query:
            pre = urllib.parse.parse_qs(u.query)["prefix"][0]
            tags = sorted({k[4:].split("/")[0] for k in store if k.startswith(pre) and "/" in k[4:]})
            x = "".join("<CommonPrefixes><Prefix>ail/%s/</Prefix></CommonPrefixes>" % t for t in tags)
            d = ("<ListBucketResult>%s</ListBucketResult>" % x).encode()
        else:
            k = u.path[1:]
            k = k.split("/", 1)[1] if k.startswith("bucket/") else k
            if k not in store: self.send_response(404); self.send_header("Content-Length", "0"); self.end_headers(); return
            d = store[k]
        self.send_response(200); self.send_header("Content-Length", str(len(d))); self.end_headers()
        if body: self.wfile.write(d)
    def do_GET(self): self._get(True)
    def do_HEAD(self): self._get(False)
http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), H).serve_forever()
PY
port=$((20000 + RANDOM % 20000))
python3 "$tmp/mock.py" "$port" & pid=$!
for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do rc=0; curl -s -o /dev/null "http://127.0.0.1:$port/x" || rc=$?; [ "$rc" != 7 ] && break; sleep 0.3; done
export R2_ACCOUNT_ID=a R2_ACCESS_KEY_ID=k R2_SECRET_ACCESS_KEY=s R2_BUCKET=bucket R2_ENDPOINT="http://127.0.0.1:$port"
export SEED_HOST="http://127.0.0.1:$port/bucket" SEED_COMMIT=c0ffee SEED_INDEX_FLOOR=seed-2000
pub="$here/seed-publish.sh"
sum() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
fail() { echo "FAIL: $*" >&2; exit 1; }
mk() {   # mk DIR NAME...: fake seeds and their seeds.sha256
    local d="$1"; shift; mkdir -p "$d"; : > "$d/seeds.sha256"
    for n in "$@"; do echo "bytes of $n in $d" > "$d/$n"; echo "$(sum "$d/$n")  $n" >> "$d/seeds.sha256"; done
}
get() { curl -fsS "$SEED_HOST/ail/$1"; }
code() { curl -s -o /dev/null -w '%{http_code}' "$SEED_HOST/ail/$1"; }
mac=ail-seed-aarch64-macos; lin=ail-seed-x86_64-linux; la=ail-seed-aarch64-linux; win=ail-seed-x86_64-windows.exe
t=seed-2026.11.29x

# 1. a subset without --partial is refused and uploads nothing
mk "$tmp/p1" $mac $lin
"$pub" $t "$tmp/p1" 2>/dev/null && fail "subset published without --partial"
[ "$(code $t/manifest.json)" = 404 ] || fail "refused publish left a manifest"
# 2. partial publish: assets, complete:false, latest.json untouched
"$pub" --partial $t "$tmp/p1" 2>/dev/null || fail "partial publish"
get $t/manifest.json | grep -q '"complete":false' || fail "partial manifest not complete:false"
get $t/manifest.json | grep -q "\"commit\":\"c0ffee\"" || fail "commit missing"
[ "$(code latest.json)" = 404 ] || fail "latest.json moved for a partial tag"
[ "$(get $t/$mac | wc -c)" = "$(wc -c < "$tmp/p1/$mac")" ] || fail "asset not served"
get index.json | grep -q "$t" || fail "partial tag missing from index.json"
# 3. publishing the same tag again is refused
"$pub" --partial $t "$tmp/p1" 2>/dev/null && fail "re-publish allowed"
# 4. add: wrong commit, existing asset, tampered input are all refused and change nothing
mk "$tmp/a1" $win
before="$(get $t/manifest.json)"; beforeS="$(get $t/seeds.sha256)"
SEED_COMMIT=deadbeef "$pub" --add $t "$tmp/a1" 2>/dev/null && fail "add from another commit allowed"
mk "$tmp/a2" $mac; "$pub" --add $t "$tmp/a2" 2>/dev/null && fail "add replaced an existing asset"
mk "$tmp/a3" $win; echo tampered >> "$tmp/a3/$win"; "$pub" --add $t "$tmp/a3" 2>/dev/null && fail "add with a bad hash allowed"
"$pub" --add seed-2026.11.29nope "$tmp/a1" 2>/dev/null && fail "add to an unpublished tag allowed"
[ "$(get $t/manifest.json)" = "$before" ] && [ "$(get $t/seeds.sha256)" = "$beforeS" ] || fail "a refused add changed the tag"
[ "$(code $t/$win)" = 404 ] || fail "a refused add left an asset"
# 5. add with the other three still missing keeps it partial
mk "$tmp/a4" $la; "$pub" --add $t "$tmp/a4" 2>/dev/null || fail "add linux-arm"
get $t/manifest.json | grep -q '"complete":false' || fail "still-partial tag marked complete"
[ "$(code latest.json)" = 404 ] || fail "latest.json moved for a still-partial tag"
# 6. the last platform completes the tag: merged hashes, complete:true, latest.json moves, old assets unchanged
"$pub" --add $t "$tmp/a1" 2>/dev/null || fail "add windows"
get $t/manifest.json | grep -q '"complete":true' || fail "complete tag not complete:true"
[ "$(get $t/seeds.sha256 | wc -l | tr -d ' ')" = 4 ] || fail "merged seeds.sha256 isn't four lines"
[ "$(get $t/seeds.sha256 | awk '{print $2}' | tr '\n' ' ')" = "$mac $lin $la $win " ] || fail "merged order"
grep -q "^$(sum "$tmp/p1/$mac")  $mac\$" "$tmp/a1/seeds.merged.sha256" || fail "merged file lost the macOS hash"
[ "$(get $t/$mac | cut -c1-40)" = "$(cut -c1-40 "$tmp/p1/$mac")" ] || fail "existing asset changed"
get latest.json | grep -q "\"tag\":\"$t\"" || fail "latest.json didn't move"
get index.json | grep -q '"complete":true' || fail "index.json not refreshed"
# 7. a normal four-platform publish still works and moves latest.json
mk "$tmp/f" $mac $lin $la $win; "$pub" seed-2026.11.30a "$tmp/f" 2>/dev/null || fail "full publish"
get latest.json | grep -q '"tag":"seed-2026.11.30a"' || fail "full publish didn't move latest.json"
get seed-2026.11.30a/manifest.json | grep -q '"complete":true' || fail "full manifest not complete:true"
# 8. a release's seed has the release's name; the index has the releases first, newest first, then the dated ones
for v in v0.9.0 v0.10.0 v0.3.1; do "$pub" $v "$tmp/f" 2>/dev/null || fail "publish $v"; done
get latest.json | grep -q '"tag":"v0.3.1"' || fail "a release's seed didn't move latest.json"
[ "$(get index.json | grep -o '"tag":"[^"]*"' | cut -d'"' -f4 | tr '\n' ' ')" = "v0.10.0 v0.9.0 v0.3.1 seed-2026.11.30a $t " ] || fail "index order: $(get index.json | grep -o '"tag":"[^"]*"' | tr '\n' ' ')"
for b in v0.3 v0.3.1x "v0.3.1 " seed- ../x 0.3.1 "v0.3.1
v0.3.2"; do out="$("$pub" "$b" "$tmp/f" 2>&1)" && fail "bad tag '$b' published"; case "$out" in *"bad tag"*) ;; *) fail "'$b' refused for another reason: $out" ;; esac; done
# 9. prune: refuses a release's seed, and what a release pins; deletes nothing in a dry run
"$here/seed-prune.sh" v0.9.0 2>/dev/null && fail "prune took a release's seed"
if git -C "$here" rev-parse -q --verify refs/tags/v0.3.0 >/dev/null; then
    p="$(git -C "$here" show v0.3.0:tools/release/SEED_TAG)"
    out="$("$here/seed-prune.sh" "$p" 2>&1)" && fail "prune took the seed v0.3.0 needs"
    case "$out" in *"$p is the pin"*) ;; *) fail "prune refused $p for another reason: $out" ;; esac
fi
echo PASS
