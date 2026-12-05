#!/usr/bin/env bash
# net.relay (std.net.111, ADR 1509) with TLS on either side, against real peers:
# 1. a plain client -> AIL relay -> `openssl s_server -rev` over TLS 1.3, which
#    sends NewSessionTickets after the handshake (the relay must not stall on them);
# 2. a Python `ssl` client -> AIL TLS listener relay -> a plain Python echo server,
#    with a 1 MiB payload both ways.
# Run from anywhere: tools/native-tls/relay-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
pids=()
trap 'for p in "${pids[@]}"; do kill "$p" 2>/dev/null || true; done; rm -rf "$tmp"' EXIT
(cd "$tmp" &&
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca.key -out ca.pem \
    -subj "/CN=AIL Local CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
    -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null &&
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout leaf.key -out leaf.csr -subj "/CN=localhost" 2>/dev/null &&
  printf "subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > ext.cnf &&
  openssl x509 -req -in leaf.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out leaf.pem -days 30 -extfile ext.cnf 2>/dev/null)
cat > "$tmp/relay.ail" <<'P'
use std.net

## args: mode (tls-back | tls-front), front port file, backend port, [cert key]
fn main() !
    mode := env.args()[0]
    bport := env.args()[2].to_int() else 0
    mut front := net.listen("127.0.0.1:0")?
    if mode == "tls-front"
        front.close()
        front = net.listen_tls("127.0.0.1:0", env.args()[3], env.args()[4])?
    fs.write_text(env.args()[1], front.addr().split(":")[1])?
    a := front.accept()?
    b := if mode == "tls-back" then net.connect_tls("localhost", bport)? else net.connect("127.0.0.1", bport)?
    up, down := net.relay(a, b, 3000)?
    print("relayed {up} {down}")
    a.close()
    b.close()
P
cat > "$tmp/peer.py" <<'P'
import socket, ssl, sys, threading, time
mode, pfile, ca = sys.argv[1], sys.argv[2], sys.argv[3]
for _ in range(600):
    try:
        port = int(open(pfile).read()); break
    except Exception:
        time.sleep(0.05)
s = socket.create_connection(("127.0.0.1", port))
if mode == "tls-front":
    ctx = ssl.create_default_context(cafile=ca)
    s = ctx.wrap_socket(s, server_hostname="localhost")
    data = bytes(range(256)) * 4096
    threading.Thread(target=lambda: s.sendall(data)).start()
    got = b""
    while len(got) < len(data):
        k = s.recv(65536)
        if not k: break
        got += k
    print("tls-front", "ok" if got == data else f"BAD {len(got)}")
else:
    s.sendall(b"hello\nrelay world\n")
    got = b""
    while got.count(b"\n") < 2:
        k = s.recv(4096)
        if not k: break
        got += k
    print("tls-back", "ok" if got == b"olleh\ndlrow yaler\n" else f"BAD {got!r}")
s.close()
P
cat > "$tmp/echo.py" <<'P'
import socket, sys
l = socket.socket(); l.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
l.bind(("127.0.0.1", 0)); l.listen(1)
open(sys.argv[1], "w").write(str(l.getsockname()[1]))
c, _ = l.accept()
while True:
    k = c.recv(65536)
    if not k: break
    c.sendall(k)
P
./ail build "$tmp/relay.ail" -o "$tmp/relay" >/dev/null
fail=0
# 1. TLS to the backend.
bport=$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
openssl s_server -accept "$bport" -cert "$tmp/leaf.pem" -key "$tmp/leaf.key" -rev -quiet > "$tmp/s.log" 2>&1 &
pids+=($!)
for _ in $(seq 100); do
  python3 -c "import socket,sys; socket.create_connection(('127.0.0.1', $bport)).close()" 2>/dev/null && break
  sleep 0.05
done
SSL_CERT_FILE="$tmp/ca.pem" "$tmp/relay" tls-back "$tmp/p1" "$bport" > "$tmp/r1.out" 2>&1 &
pids+=($!)
python3 "$tmp/peer.py" tls-back "$tmp/p1" "$tmp/ca.pem" | tee "$tmp/c1.out"
kill "${pids[0]}" 2>/dev/null || true
wait "${pids[1]}" || true
grep -q "tls-back ok" "$tmp/c1.out" || fail=1
cat "$tmp/r1.out"
# 2. TLS from the client.
python3 "$tmp/echo.py" "$tmp/e2" &
pids+=($!)
for _ in $(seq 100); do [ -s "$tmp/e2" ] && break; sleep 0.05; done
"$tmp/relay" tls-front "$tmp/p2" "$(cat "$tmp/e2")" "$tmp/leaf.pem" "$tmp/leaf.key" > "$tmp/r2.out" 2>&1 &
pids+=($!)
python3 "$tmp/peer.py" tls-front "$tmp/p2" "$tmp/ca.pem" | tee "$tmp/c2.out"
wait "${pids[3]}" || true
grep -q "tls-front ok" "$tmp/c2.out" || fail=1
cat "$tmp/r2.out"
if [ $fail = 0 ]; then echo "RELAY-CHECK GREEN"; else echo "RELAY-CHECK RED"; exit 1; fi
