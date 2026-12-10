# Used by tools/native-tls/proxy-check.sh (std.net.120-121, ADR 1553): a TLS client behind a PROXY protocol
# header, with Python's ssl module over memory buffers, so the header and the ClientHello go out in the
# same write (`together`), or the header one byte at a time and the ClientHello after it (`split`).
import socket, ssl, sys, time

port, ca, version, mode, tls = int(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5]
line = sys.argv[6] if len(sys.argv) > 6 else "hi"
if version == "v1":
    header = b"PROXY TCP4 192.0.2.1 198.51.100.2 51000 443\r\n"
else:
    header = b"\r\n\r\n\x00\r\nQUIT\n\x21\x11\x00\x0c" + bytes([192, 0, 2, 1, 198, 51, 100, 2, 0xc7, 0x38, 1, 0xbb])
ctx = ssl.create_default_context(cafile=ca)
ctx.set_alpn_protocols(["h2", "http/1.1"])
if tls == "tls12":
    ctx.maximum_version = ssl.TLSVersion.TLSv1_2
inb, outb = ssl.MemoryBIO(), ssl.MemoryBIO()
obj = ctx.wrap_bio(inb, outb, server_hostname="a.test")
s = socket.create_connection(("127.0.0.1", port), timeout=20)
try:
    obj.do_handshake()
except ssl.SSLWantReadError:
    pass
hello = outb.read()
if mode == "together":
    s.sendall(header + hello)
elif mode == "garbage":
    s.sendall(header + b"\x16\x03\x01\x00\x05\x02\x00\x00\x01\x00")
else:
    for b in header:
        s.sendall(bytes([b]))
        time.sleep(0.002)
    time.sleep(0.05)
    s.sendall(hello)
def pump():
    data = outb.read()
    if data:
        s.sendall(data)
while True:
    try:
        obj.do_handshake()
        pump()
        break
    except ssl.SSLWantReadError:
        pump()
        d = s.recv(65536)
        if not d:
            print("closed during the handshake"); sys.exit(0)
        inb.write(d)
    except ssl.SSLError as e:
        print("alert", e.reason); sys.exit(0)
obj.write((line + "\n").encode())
pump()
got = b""
while b"\n" not in got:
    try:
        got += obj.read(4096)
    except ssl.SSLWantReadError:
        d = s.recv(65536)
        if not d:
            break
        inb.write(d)
print(got.decode().strip(), "|", obj.version(), obj.selected_alpn_protocol())
