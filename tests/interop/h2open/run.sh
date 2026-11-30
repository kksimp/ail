#!/usr/bin/env bash
# net.open over HTTP/2 (std.net.90) against a real HTTP/2 server: the `h2` Python library over TLS with ALPN.
#   tests/interop/h2open/run.sh        from the repo root; needs python3, openssl; installs h2 into a venv under $WORK
# Every case's output is checked, and so is what the server saw (connections, resets). Exit 1 when one fails.
set -u
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
HERE=$ROOT/tests/interop/h2open
WORK=${WORK:-${TMPDIR:-/tmp}/ail-h2open}
mkdir -p "$WORK"
cd "$ROOT" || exit 2
[ -x "$WORK/venv/bin/python" ] || { python3 -m venv "$WORK/venv" && "$WORK/venv/bin/pip" -q install h2 || exit 2; }
./ail build "$HERE/cli.ail" -o "$WORK/cli" >"$WORK/build.log" 2>&1 || { cat "$WORK/build.log"; exit 2; }
openssl req -x509 -newkey rsa:2048 -nodes -keyout "$WORK/key.pem" -out "$WORK/cert.pem" -days 2 -subj "/CN=localhost" \
  -addext "subjectAltName=DNS:localhost,IP:127.0.0.1" >/dev/null 2>&1 || exit 2
PORT=$(python3 -c 'import socket;s=socket.socket();s.bind(("127.0.0.1",0));print(s.getsockname()[1])')
STATS=$WORK/stats.txt
: >"$STATS"
"$WORK/venv/bin/python" "$HERE/server.py" "$WORK/cert.pem" "$WORK/key.pem" "$PORT" "$STATS" >"$WORK/server.log" 2>&1 &
SRV=$!
trap 'kill $SRV 2>/dev/null' EXIT
for _ in $(seq 50); do grep -q ready "$STATS" && break; sleep 0.1; done
export SSL_CERT_FILE=$WORK/cert.pem
BASE=https://localhost:$PORT
FAIL=0
# case NAME EXPECTED_OUTPUT CONNS RESETS ARGS...: CONNS (a regex) and RESETS are what the server must have counted.
case_() {
  name=$1; want=$2; conns=$3; resets=$4; shift 4
  : >"$STATS"
  got=$(timeout 90 "$WORK/cli" "$BASE" "$@" 2>&1)
  gc=$(grep -c '^conn' "$STATS"); gr=$(grep -c '^reset' "$STATS")
  if [ "$got" = "$want" ] && [[ $gc =~ ^($conns)$ ]] && [ "$gr" = "$resets" ]; then
    echo "PASS $name"
  else
    echo "FAIL $name: conns $gc (want $conns), resets $gr (want $resets)"; echo "--- got"; echo "$got"; echo "--- want"; echo "$want"
    FAIL=1
  fi
}
case_ big-1MB "200 h2open
read 1000000" 1 0 big 1000000
case_ big-empty "200 h2open
read 0" 1 0 big 0
case_ big-30MB-over-the-window "200 h2open
read 30000000" 1 0 big 30000000
case_ slow-first-piece-early "first 1000 early true
rest 5000" 1 0 slow
case_ small-then-end "200 5
end 0" 1 0 small
case_ redirect-followed "200 5" 1 0 redirect
case_ redirect-not-followed "302 /small" 1 0 noredirect
case_ no-content "204 0" 1 0 nothing
case_ not-found "404 0" 1 0 missing
case_ multiplexed-with-open-body "small 200 small
second 300000
first 2000000" 1 0 multiplex
case_ close-early "after close 200 small
read after close: net.NetKind.Closed
0" 1 1 close
case_ unread-body-stops-at-window "small 200
read 20000000" 1 0 unread
case_ stalled-body-times-out "head 200
stalled: net.NetKind.TimedOut" 1 1 stall
case_ six-tasks-one-connection "six streams 2100000" "1|2" 0 tasks   # tasks that start together may dial twice (as net.request does)
exit $FAIL
