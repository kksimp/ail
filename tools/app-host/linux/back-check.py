#!/usr/bin/env python3
"""Checks std.app.57 in the Linux host: what a window shows where nothing is drawn, on a screen of its own.

    tools/app-host/linux/run.sh && xvfb-run -a -s "-screen 0 1600x1000x24" tools/app-host/linux/back-check.py

Needs xvfb, xdotool and ImageMagick's `import` and `convert`. Prints one line per check, then GREEN or RED.
"""
import json, os, re, signal, subprocess, sys, tempfile, time

HOST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "build", "ail-app-host")
W, H = 1000, 720
BACK = 0x102030
CANVAS = {"kind": "Canvas", "id": "g", "w": 0, "h": 0, "ops": []}
bad = 0


def run(*cmd):
    return subprocess.run(cmd, capture_output=True, text=True).stdout


def colors(shot):
    """The colors in the window and how many pixels have each."""
    wid = run("xdotool", "search", "--name", "backcheck").split()[-1]
    at = dict(re.findall(r"(\w+)=(-?\d+)", run("xdotool", "getwindowgeometry", "--shell", wid)))
    run("import", "-window", "root", "-crop", "{WIDTH}x{HEIGHT}+{X}+{Y}".format(**at), "+repage", shot)
    found = re.findall(r"(\d+): .*?#([0-9A-F]{6})", run("convert", shot, "-depth", "8", "-alpha", "off", "-format", "%c", "histogram:info:-"))
    return wid, {int(c, 16): int(n) for n, c in found}


def expect(what, seen, only):
    global bad
    ok = set(seen) == {only}
    bad += not ok
    print(("ok   " if ok else "RED  ") + what, "" if ok else {"%06x" % c: n for c, n in seen.items()})


with tempfile.TemporaryDirectory() as tmp:
    shot, frames = tmp + "/shot.png", tmp + "/frames"
    with open(frames, "wb") as f:
        f.truncate(W * 4 * H * 2)
    p = subprocess.Popen([HOST], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, text=True)

    def send(wait=0.7, **line):
        p.stdin.write(json.dumps(line) + "\n")
        p.stdin.flush()
        time.sleep(wait)

    def view(**more):
        send(v=1, t="view", title="backcheck", focus="", tree=CANVAS, **more)

    view()
    time.sleep(1)
    wid, plain = colors(shot)
    theme = max(plain, key=plain.get)
    expect("no color asked for: the theme's", plain, theme)
    view(background=BACK)
    expect("a canvas with no fill", colors(shot)[1], BACK)
    send(t="gpuwin", id="g", w=W, h=H, stride=W * 4, offset=0, count=2, path=frames, fit=False, focus=False)
    expect("a 3-D view with no picture yet", colors(shot)[1], BACK)
    run("xdotool", "windowsize", wid, "1200", "860")
    time.sleep(0.7)
    expect("the same, larger", colors(shot)[1], BACK)
    os.kill(p.pid, signal.SIGSTOP)
    run("xdotool", "windowsize", wid, "1240", "880")
    time.sleep(0.3)
    expect("larger while the host is busy", colors(shot)[1], BACK)
    os.kill(p.pid, signal.SIGCONT)
    send(t="viewoff", id="g")
    expect("the 3-D view taken away", colors(shot)[1], BACK)
    view()
    expect("taken back: the theme's again", colors(shot)[1], theme)
    p.stdin.close()
    p.wait(5)
print("back-check: " + ("RED" if bad else "GREEN"))
sys.exit(1 if bad else 0)
