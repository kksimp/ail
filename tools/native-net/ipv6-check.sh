#!/usr/bin/env bash
# IPv6 in std.net (std.net.85-89, ADR 1376) against real tools on a host that has IPv6 loopback:
# a Python listener on [::1] reached by `net.get` and `net.connect`, `curl -6` and `curl -4` against
# an AIL server on [::1] and on [::] (dual stack), a name with both families reached through a
# listener that has only one, and the RFC 8305 timing: when the IPv6 address does not answer
# (needs root: ip6tables drops its SYNs), the IPv4 attempt starts 250 ms later.
# Run from anywhere: tools/native-net/ipv6-check.sh. Exits 0 with "skipped" where there is no IPv6.
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 - <<'P' || { echo "ipv6-check: skipped (no IPv6 loopback)"; exit 0; }
import socket
s = socket.socket(socket.AF_INET6); s.bind(("::1", 0))
P
tmp=$(mktemp -d)
pids=""
trap 'for p in $pids; do kill $p 2>/dev/null || true; done; rm -rf "$tmp"' EXIT
fail=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fail=1; }

cat > "$tmp/client.ail" <<'P'
use std.net

fn main()
    url := env.args()[0]
    r := net.get(url) else err
        print("error: {err}")
        return
    print("{r.status} {r.body}")
    c := net.connect("::1", env.args()[1].to_int() else 0) else err
        print("connect error: {err}")
        return
    print("peer {c.peer()}")
P
cat > "$tmp/server.ail" <<'P'
use std.net

fn main() !
    srv := net.serve(env.args()[0])?
    while true
        ex := srv.accept()?
        ex.respond(net.Response(status: 200, headers: {}, body: "hello from ail"))?
P
cat > "$tmp/pyserver.py" <<'P'
import socket, sys
s = socket.socket(socket.AF_INET6); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(("::1", 0)); s.listen(8)
print(s.getsockname()[1], flush=True)
while True:
    c, a = s.accept()
    try:
        c.recv(4096)
        c.sendall(b"HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nv6")
    finally:
        c.close()
P

# 1. AIL client against a Python listener on [::1]: URL literal, and connect("::1", port).
python3 "$tmp/pyserver.py" > "$tmp/port" & pids="$pids $!"
for i in 1 2 3 4 5 6 7 8 9 10; do [ -s "$tmp/port" ] && break; sleep 0.2; done
port=$(cat "$tmp/port")
out=$(./ail run "$tmp/client.ail" "http://[::1]:$port/" "$port" 2>&1)
echo "$out" | grep -q "^200 v6" && ok "net.get http://[::1]:port/" || bad "net.get [::1]: $out"
echo "$out" | grep -q "^peer \[::1\]:$port" && ok "connect(\"::1\", port) peer text" || bad "peer text: $out"

# 2. curl against an AIL server on [::1] and on [::].
# A fixed port each: a redirected `print` is not flushed, so the server cannot announce its port.
for bind in "[::1]:24690" "[::]:24691"; do
  p=${bind##*:}
  ./ail run "$tmp/server.ail" "$bind" > "$tmp/srv.out" 2>&1 & pids="$pids $!"
  got=""
  for i in $(seq 1 30); do
    got=$(curl -6 -s "http://[::1]:$p/" 2>/dev/null || true)
    [ -n "$got" ] && break
    sleep 1
  done
  [ "$got" = "hello from ail" ] && ok "curl -6 to AIL on $bind" || bad "curl -6 to $bind"
  if [ "$bind" = "[::]:24691" ]; then
    [ "$(curl -4 -s "http://127.0.0.1:$p/")" = "hello from ail" ] && ok "curl -4 to the dual-stack listener" || bad "curl -4 to [::]"
  fi
done

# 3. lookup_all of localhost has both; a connect to localhost reaches a listener that has only IPv4.
cat > "$tmp/he.ail" <<'P'
use std.net

fn main() !
    print(net.lookup_all("localhost")?)
    l := net.listen("127.0.0.1:0")?
    port := l.addr().split(":")[1].to_int() else 0
    c := net.connect("localhost", port)?
    print("peer {c.peer()}")
P
out=$(./ail run "$tmp/he.ail" 2>&1)
echo "$out" | grep -q '^\["::1", "127.0.0.1"\]' && echo "$out" | grep -q "^peer 127.0.0.1:" \
  && ok "refused ::1 falls back to 127.0.0.1" || bad "fallback: $out"

# 4. RFC 8305 timing: SYNs to [::1]:PORT dropped, so the IPv6 attempt hangs and IPv4 starts at 250 ms.
if [ "$(id -u)" = 0 ] && command -v ip6tables >/dev/null; then
  cat > "$tmp/race.ail" <<'P'
use std.net
use std.time

fn main() !
    l := net.listen("127.0.0.1:0")?
    port := l.addr().split(":")[1].to_int() else 0
    print(port)
    t0 := time.mono_ns()
    c := net.connect("localhost", port)?
    print("peer {c.peer()} after {time.since_ms(t0)}")
P
  # Learn the port first from a run that fails the connect, then block it: use a fixed port instead.
  sed -i 's|net.listen("127.0.0.1:0")|net.listen("127.0.0.1:24681")|' "$tmp/race.ail"
  ip6tables -A INPUT -p tcp --dport 24681 -j DROP
  out=$(./ail run "$tmp/race.ail" 2>&1 || true)
  ip6tables -D INPUT -p tcp --dport 24681 -j DROP
  ms=$(echo "$out" | sed -n 's/.*after \([0-9]*\)$/\1/p')
  if [ -n "$ms" ] && [ "$ms" -ge 240 ] && [ "$ms" -lt 600 ]; then ok "IPv4 attempt starts ~250 ms after a hung IPv6 one ($ms ms)"; else bad "timing: $out"; fi
else
  echo "skip RFC 8305 timing (needs root and ip6tables)"
fi
[ $fail = 0 ] && echo "ipv6-check: all passed" || { echo "ipv6-check: FAILED"; exit 1; }
