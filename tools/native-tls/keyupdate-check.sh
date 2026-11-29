#!/usr/bin/env bash
# A server's TLS 1.3 KeyUpdate that asks for ours (ADR 1342) while another task
# writes on the same connection: the answer and the key switch are one step under
# the connection's write lock, so no record is sealed with a key the peer has
# not switched to. `openssl s_server` is asked for a KeyUpdate (the `K` command) every
# 20 ms while the client writes 3000 lines; every line must arrive, and the
# server log must show no decryption error.
# Run from anywhere: tools/native-tls/keyupdate-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
srv=""; feeder=""
trap 'kill $srv $feeder 2>/dev/null || true; rm -rf "$tmp"' EXIT
(cd "$tmp" &&
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca.key -out ca.pem \
    -subj "/CN=AIL Local CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
    -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null &&
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout leaf.key -out leaf.csr -subj "/CN=localhost" 2>/dev/null &&
  printf "subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > ext.cnf &&
  openssl x509 -req -in leaf.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out leaf.pem -days 30 -extfile ext.cnf 2>/dev/null)
cat > "$tmp/ku.ail" <<'P'
use std.net

fn reader(c net.Conn) int
    mut n := 0
    while true
        got := c.read_line() else err
            break
        line := got else break
        n += 1
        if line == "bye"
            break
    n

fn writer(c net.Conn, k int) ! net.NetError
    for i in 0..750
        c.write("line {k}-{i} 0123456789012345678901234567890123456789\n")?

fn main() !
    port := env.args()[0].to_int() else 0
    c := net.connect_tls("localhost", port)?
    r := spawn reader(c)
    g := TaskGroup[! net.NetError]()
    for k in 0..4
        g.add(spawn writer(c, k))
    g.wait_all()?
    print("written")
    # The server answers `end` with `bye` (its stdin loop sends it too).
    n := r.wait()?
    print("read {n > 0}")
    c.close()
P
./ail build "$tmp/ku.ail" -o "$tmp/ku" > /dev/null
port=$((20000 + RANDOM % 20000))
fifo="$tmp/in"; mkfifo "$fifo"
openssl s_server -accept $port -cert "$tmp/leaf.pem" -key "$tmp/leaf.key" -tls1_3 -quiet < "$fifo" > "$tmp/srv.out" 2> "$tmp/srv.err" &
srv=$!
( exec 3> "$fifo"; i=0; while [ $i -lt 400 ]; do echo K >&3; sleep 0.02; i=$((i+1)); done; echo bye >&3; sleep 5 ) &
feeder=$!
sleep 1
got=$(SSL_CERT_FILE="$tmp/ca.pem" timeout 60 "$tmp/ku" $port 2>&1 | tr '\n' ' ')
kill $srv $feeder 2>/dev/null || true
lines=$(grep -c "^line " "$tmp/srv.out" || true)
bad=$(grep -ci "bad record mac\|decryption failed\|alert" "$tmp/srv.err" || true)
if [ "$lines" != 3000 ] || [ "$bad" != 0 ]; then
  echo "FAIL: client said '$got'; server got $lines of 3000 lines; $bad errors"; head -5 "$tmp/srv.err"; exit 1
fi
echo "ok keyupdate under writes: client said '$got'; 3000 lines arrived, no errors"
