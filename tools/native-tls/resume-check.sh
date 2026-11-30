#!/usr/bin/env bash
# TLS 1.3 session resumption (ADR 1339) of the native client against a live
# `openssl s_server`: the first request is a full handshake and keeps the
# NewSessionTicket the server sends, the second resumes with it (`AIL_NET_DEBUG`
# names the handshake), for AES-128, AES-256 and ChaCha20 suites, and against a
# server that sends no tickets (every handshake stays full), and from six tasks at
# once (#1739: no request fails, and most handshakes resume).
# Run from anywhere: tools/native-tls/resume-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
srv=""
trap 'kill $srv 2>/dev/null || true; rm -rf "$tmp"' EXIT
(cd "$tmp" &&
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca.key -out ca.pem \
    -subj "/CN=AIL Local CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
    -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null &&
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout leaf.key -out leaf.csr -subj "/CN=localhost" 2>/dev/null &&
  printf "subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > ext.cnf &&
  openssl x509 -req -in leaf.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out leaf.pem -days 30 -extfile ext.cnf 2>/dev/null)
cat > "$tmp/get.ail" <<'P'
use std.net

fn main()
    url := env.args()[0]
    mut o := net.options()
    o.headers["Connection"] = "close"
    for i in 0..3
        r := net.request("GET", url, o) else err
            print("error: {err}")
            return
        print("{r.status}")
P
cat > "$tmp/stale.ail" <<'P'
use std.fs
use std.net
use std.time

fn main()
    url := env.args()[0]
    mut o := net.options()
    o.headers["Connection"] = "close"
    for i in 0..2
        if i == 1
            fs.write_text("{env.args()[1]}/first", "x") else err
                return
            for _ in 0..200
                if fs.exists("{env.args()[1]}/restarted")
                    break
                time.sleep_ms(50)
        r := net.request("GET", url, o) else err
            print("error: {err}")
            return
        print("{r.status}")
P
cat > "$tmp/race.ail" <<'P'
use std.net

fn lane(queue Channel[int])
    mut o := net.options()
    o.headers["Connection"] = "close"
    for i in queue
        r := net.request_bytes("GET", "{env.args()[0]}r{i}", o) else err
            print("ERR {err.message}")
            continue
        if r.status != 200
            print("status {r.status}")

fn main()
    queue := Channel[int](60)
    for i in 0..60
        queue.send(i)
    queue.close()
    g := TaskGroup()
    for _ in 0..6
        g.add(spawn lane(queue))
    g.wait_all() else return
    st := net.stats()
    print("stats {st["tls_full_handshakes"]} {st["tls_resumed_handshakes"]}")
P
./ail build "$tmp/get.ail" -o "$tmp/x64" > /dev/null
./ail build "$tmp/race.ail" -o "$tmp/race" > /dev/null
./ail build "$tmp/stale.ail" -o "$tmp/stale" > /dev/null
check() {
  name=$1; want=$2; shift 2
  port=$((20000 + RANDOM % 20000))
  openssl s_server -accept $port -cert "$tmp/leaf.pem" -key "$tmp/leaf.key" -www -tls1_3 "$@" > "$tmp/srv.log" 2>&1 &
  srv=$!
  sleep 1
  got=$(SSL_CERT_FILE="$tmp/ca.pem" AIL_NET_DEBUG=1 AIL_HTTP2=0 "$tmp/x64" "https://localhost:$port/" 2>&1 | grep -E "^tls:|^[0-9]|error" | sed 's/localhost //' | tr '\n' ' ')
  kill $srv 2>/dev/null || true; wait $srv 2>/dev/null || true; srv=""
  if [ "$got" != "$want" ]; then echo "FAIL $name"; echo " want $want"; echo " got  $got"; exit 1; fi
  echo "ok $name: $got"
}
check "AES-128-GCM" "tls: full handshake 200 tls: resumed handshake 200 tls: resumed handshake 200 " -ciphersuites TLS_AES_128_GCM_SHA256
check "AES-256-GCM (SHA-384)" "tls: full handshake 200 tls: resumed handshake 200 tls: resumed handshake 200 " -ciphersuites TLS_AES_256_GCM_SHA384
check "ChaCha20-Poly1305" "tls: full handshake 200 tls: resumed handshake 200 tls: resumed handshake 200 " -ciphersuites TLS_CHACHA20_POLY1305_SHA256
check "no tickets sent" "tls: full handshake 200 tls: full handshake 200 tls: full handshake 200 " -num_tickets 0
# Six tasks to one host with tickets on: no request fails (the ticket entry used to be a bytes block the
# collector did not scan, so a ticket's key could be freed mid-handshake), and at least half resume.
port=$((20000 + RANDOM % 20000))
openssl s_server -accept $port -cert "$tmp/leaf.pem" -key "$tmp/leaf.key" -www -tls1_3 > "$tmp/srv.log" 2>&1 &
srv=$!
sleep 1
out=$(SSL_CERT_FILE="$tmp/ca.pem" AIL_NET_DEBUG=1 AIL_HTTP2=0 "$tmp/race" "https://localhost:$port/" 2>&1)
kill $srv 2>/dev/null || true; wait $srv 2>/dev/null || true; srv=""
errs=$(printf '%s\n' "$out" | grep -c -E "^ERR|^status" || true)
res=$(printf '%s\n' "$out" | grep -c "resumed handshake" || true)
if [ "$errs" != 0 ] || [ "$res" -lt 30 ]; then echo "FAIL six tasks: $errs errors, $res resumed"; exit 1; fi
# net.stats() (std.net.78) counts the same handshakes the debug lines name.
full=$(printf '%s\n' "$out" | grep -c "full handshake" || true)
if ! printf '%s\n' "$out" | grep -q "^stats $full $res$"; then echo "FAIL net.stats: want 'stats $full $res'"; printf '%s\n' "$out" | grep "^stats"; exit 1; fi
echo "ok six tasks: 0 errors, $res resumed"
# A server restarted between the requests no longer knows the ticket: the client
# offers it, the server ignores it and the handshake is full again.
port=$((20000 + RANDOM % 20000))
start() { openssl s_server -accept $port -cert "$tmp/leaf.pem" -key "$tmp/leaf.key" -www -tls1_3 > "$tmp/srv.log" 2>&1 & srv=$!; sleep 1; }
start
(SSL_CERT_FILE="$tmp/ca.pem" AIL_NET_DEBUG=1 AIL_HTTP2=0 "$tmp/stale" "https://localhost:$port/" "$tmp" 2>&1 | grep -E "^tls:|^[0-9]|error" | sed 's/localhost //' | tr '\n' ' ' > "$tmp/stale.out") &
cl=$!
for _ in $(seq 100); do [ -e "$tmp/first" ] && break; sleep 0.1; done
kill $srv; wait $srv 2>/dev/null || true
start
touch "$tmp/restarted"
wait $cl
got=$(cat "$tmp/stale.out")
want="tls: full handshake 200 tls: full handshake 200 "
if [ "$got" != "$want" ]; then echo "FAIL stale ticket"; echo " want $want"; echo " got  $got"; exit 1; fi
echo "ok stale ticket: $got"
