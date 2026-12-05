# The TLS-ALPN-01 responder for tools/acme-interop/run.sh. std.net's TLS server refuses a certificate with an
# unknown critical extension, and the challenge certificate's acmeIdentifier must be critical (RFC 8737), so
# until std.net serves it, this serves the certificate client.ail wrote. Usage: python3 alpn.py WORK_DIR
import os, socket, ssl, sys, time

work = sys.argv[1]
srv = socket.create_server(("127.0.0.1", 5001), reuse_port=False)
while True:
    conn, _ = srv.accept()
    ready = os.path.join(work, "alpn.ready")
    if not os.path.exists(ready):
        conn.close()
        continue
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.set_alpn_protocols(["acme-tls/1"])
    ctx.load_cert_chain(os.path.join(work, "alpn.pem"), os.path.join(work, "alpn.key"))
    try:
        with ctx.wrap_socket(conn, server_side=True) as s:
            time.sleep(0.05)
    except (ssl.SSLError, OSError):
        pass
