# 300 connects at once to a listener in one process, no AIL: how many the system never hands to accept.
import socket, threading, sys, time
bad = 0
for r in range(int(sys.argv[1])):
    l = socket.socket(); l.bind(("127.0.0.1", 0)); l.listen(4096); l.settimeout(3)
    errs = []; cl = []
    def go():
        s = socket.socket(); s.settimeout(3)
        try: s.connect(l.getsockname()); cl.append(s)
        except OSError as e: errs.append(type(e).__name__); s.close()
    ts = [threading.Thread(target=go) for _ in range(300)]
    for t in ts: t.start()
    got = []
    try:
        while len(got) < 300: got.append(l.accept()[0])
    except socket.timeout: pass
    for t in ts: t.join()
    if len(got) < 300:
        bad += 1
        if bad <= 5: print("round", r, "connected", len(cl), "accepted", len(got), "connect errors", {e: errs.count(e) for e in set(errs)})
    for s in got + cl + [l]: s.close()
    time.sleep(0.05)
print("python control:", bad, "of", sys.argv[1], "rounds lost connections")
