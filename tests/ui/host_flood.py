#!/usr/bin/env python3
"""Views sent faster than the host draws them (std.app.40): a key press and closing the window must not wait
behind them, and the last view sent must be the last one reported as drawn.

    host_flood.py x11 HOST [ARGS...]     under X, with xdotool: a key press, then the close a window manager sends
    host_flood.py plain HOST [ARGS...]   no input is sent (macOS, where a test cannot press keys unasked):
                                         the views are skipped and numbered right, and the host leaves within
                                         half a second of its input ending right after a flood

tools/app-host/linux/flood-check.sh and tools/app-host/macos/flood-check.sh build the host and run this.
Prints `flood: GREEN` or `flood: RED ...`.
"""
import ctypes, ctypes.util, json, shutil, subprocess, sys, threading, time

LIMIT_MS = 500


def view(n, fills=3000):
    ops = ",".join('{"kind":"Fill","x":%d,"y":%d,"w":40,"h":30,"color":%d}' % (i % 300, (i + n) % 200, 1000 + i) for i in range(fills))
    return ('{"v":1,"t":"view","title":"flood","focus":"page","tree":{"kind":"Canvas","id":"page","w":0,"h":0,"ops":[%s]}}\n' % ops).encode()


class ClientMessage(ctypes.Structure):
    _fields_ = [("type", ctypes.c_int), ("serial", ctypes.c_ulong), ("send_event", ctypes.c_int), ("display", ctypes.c_void_p),
                ("window", ctypes.c_ulong), ("message_type", ctypes.c_ulong), ("format", ctypes.c_int), ("data", ctypes.c_long * 5),
                ("pad", ctypes.c_long * 12)]


def ask_to_close(win):
    """What a window manager sends for the close button: WM_DELETE_WINDOW."""
    x = ctypes.CDLL(ctypes.util.find_library("X11"))
    x.XOpenDisplay.restype = ctypes.c_void_p
    x.XInternAtom.restype = ctypes.c_ulong
    x.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
    x.XSendEvent.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_long, ctypes.c_void_p]
    x.XFlush.argtypes = [ctypes.c_void_p]
    x.XCloseDisplay.argtypes = [ctypes.c_void_p]
    d = x.XOpenDisplay(None)
    e = ClientMessage()
    e.type = 33  # ClientMessage
    e.window = win
    e.message_type = x.XInternAtom(d, b"WM_PROTOCOLS", 0)
    e.format = 32
    e.data[0] = x.XInternAtom(d, b"WM_DELETE_WINDOW", 0)
    x.XSendEvent(d, win, 0, 0, ctypes.byref(e))
    x.XFlush(d)
    x.XCloseDisplay(d)


def main():
    mode = sys.argv[1]
    if mode == "x11" and not shutil.which("xdotool"):
        print("flood: xdotool is missing (apt install xdotool)")
        return 2
    host = subprocess.Popen(sys.argv[2:], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    events, lock = [], threading.Lock()

    def read():
        for raw in host.stdout:
            try:
                e = json.loads(raw)
            except ValueError:
                continue
            with lock:
                events.append((time.monotonic(), e))

    threading.Thread(target=read, daemon=True).start()

    def seen(kind, since=0.0):
        with lock:
            return [(t, e) for t, e in events if e.get("kind") == kind and t >= since]

    def wait(kind, since, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            got = seen(kind, since)
            if got:
                return (got[0][0] - since) * 1000
            time.sleep(0.002)
        return -1.0

    host.stdin.write(view(0))
    host.stdin.flush()
    if wait("presented", 0.0, 20) < 0:
        print("flood: RED the first view was never drawn")
        host.kill()
        return 1
    win = "0"
    if mode == "x11":
        found = subprocess.run(["xdotool", "search", "--name", "^flood$"], capture_output=True, text=True).stdout.split()
        if not found:
            print("flood: RED the host's window was not found")
            host.kill()
            return 1
        win = found[-1]
        subprocess.run(["xdotool", "windowfocus", win], capture_output=True)

    sent = [0]
    lines = [view(k) for k in range(1, 9)]

    def flood(stop):
        try:
            while not stop.is_set():
                host.stdin.write(lines[sent[0] % len(lines)])
                host.stdin.flush()
                sent[0] += 1
        except (BrokenPipeError, ValueError):
            pass

    def during(act):
        """Floods the host with views, calls `act` a second in, and stops 0.3 s after it returns."""
        stop = threading.Event()
        writer = threading.Thread(target=flood, args=(stop,), daemon=True)
        writer.start()
        time.sleep(1.0)
        took = act()
        if mode == "x11":
            time.sleep(0.3)
        stop.set()
        writer.join(5)
        return took

    def press():
        # The clock starts before xdotool does, so its own start-up is in the key's time.
        asked = time.monotonic()
        subprocess.run(["xdotool", "key", "--window", win, "Left"], capture_output=True)
        return wait("key", asked, 10)

    def close_it():
        asked = time.monotonic()
        ask_to_close(int(win))
        return wait("close", asked, 10)

    def nothing():
        return 0.0

    def end_input():
        # The host leaves when its input ends. The flood has just stopped: a host that queued its views
        # would still be working through them.
        asked = time.monotonic()
        try:
            host.stdin.close()
        except (BrokenPipeError, ValueError):
            pass
        try:
            host.wait(10)
        except subprocess.TimeoutExpired:
            return -1.0
        return (time.monotonic() - asked) * 1000

    key = during(press if mode == "x11" else nothing)
    # The window is still there: the last view sent must be the last one drawn.
    total = sent[0] + 1
    end = time.monotonic() + 20
    last = 0
    while time.monotonic() < end:
        got = seen("presented")
        last = got[-1][1].get("frame", 0) if got else 0
        if last == total:
            break
        time.sleep(0.01)
    frames = [e.get("frame", 0) for _, e in seen("presented")]
    rising = all(a < b for a, b in zip(frames, frames[1:]))
    # Closing takes the window away, so it comes last.
    close = during(close_it) if mode == "x11" else (during(nothing), end_input())[1]
    try:
        host.stdin.close()
    except BrokenPipeError:
        pass
    try:
        host.wait(10)
    except subprocess.TimeoutExpired:
        host.kill()
    saw = "%d views sent, %d presented events, key after %.0f ms, %s after %.0f ms, last presented %d" % (
        total, len(frames), key, "close" if mode == "x11" else "gone", close, last)
    print("flood:", saw)
    bad = []
    if not 0 <= key < LIMIT_MS:
        bad.append("the key press took too long")
    if not 0 <= close < LIMIT_MS:
        bad.append("closing took too long")
    if len(frames) >= total:
        bad.append("no view was skipped: the flood was not faster than the drawing")
    if not rising or last != total:
        bad.append("the last view sent was not the last drawn, or the numbers did not rise")
    if bad:
        print("flood: RED " + "; ".join(bad))
        return 1
    print("flood: GREEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
