#!/usr/bin/env python3
"""Checks std.gfx3d.35 in the Linux host: a 3-D view that is resized keeps its picture until the next is there.

    tools/app-host/linux/run.sh && xvfb-run -a -s "-screen 0 1600x1000x24" tools/app-host/linux/keep-check.py

Needs xvfb, xdotool and ImageMagick's `import` and `convert`. Prints one line per check, then GREEN or RED.
"""
import json, os, re, subprocess, sys, tempfile, time

HOST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "build", "ail-app-host")
BACK = "102030"
bad = 0


def run(*cmd):
    return subprocess.run(cmd, capture_output=True, text=True).stdout


def middle(window):
    """The color in the middle of `window` as it is on the screen."""
    at = dict(re.findall(r"(\w+)=(-?\d+)", run("xdotool", "getwindowgeometry", "--shell", window)))
    x, y = int(at["X"]) + int(at["WIDTH"]) // 2, int(at["Y"]) + int(at["HEIGHT"]) // 2
    shot = subprocess.run(["import", "-window", "root", "-crop", f"1x1+{x}+{y}", "+repage", "png:-"], capture_output=True).stdout
    return subprocess.run(["convert", "png:-", "-depth", "8", "-alpha", "off", "rgb:-"], input=shot, capture_output=True).stdout.hex()


def expect(what, seen, wanted):
    global bad
    bad += seen != wanted
    print(("ok   " if seen == wanted else "RED  ") + what, "" if seen == wanted else f"{seen}, not {wanted}")


with tempfile.TemporaryDirectory() as tmp:
    out = open(tmp + "/out", "w+")
    p = subprocess.Popen([HOST], stdin=subprocess.PIPE, stdout=out, stderr=subprocess.DEVNULL, text=True)

    def send(wait=0.5, **line):
        p.stdin.write(json.dumps({"v": 1, **line}) + "\n")
        p.stdin.flush()
        time.sleep(wait)

    def frames(name, w, h, color):
        """A file of two buffers, all of one color."""
        with open(tmp + "/" + name, "wb") as f:
            f.write(bytes.fromhex(color + "ff") * (w * h * 2))
        return dict(id="g", w=w, h=h, stride=w * 4, offset=0, count=2, path=tmp + "/" + name, fit=False, focus=False)

    def windows():
        """The child windows the host has named so far."""
        with open(tmp + "/out") as f:
            return re.findall(r'"x11 (\d+) ', f.read())

    send(2, t="view", title="keepcheck", focus="", background=int(BACK, 16), tree={"kind": "Canvas", "id": "g", "w": 0, "h": 0, "ops": []})
    top = run("xdotool", "search", "--name", "keepcheck").split()[-1]
    send(t="surface", **frames("one", 300, 200, "a04020"))
    send(t="present", id="g", buf=0)
    expect("copied frames", middle(top), "a04020")
    send(t="viewoff", id="g", surfaces=[], keep=True)
    expect("the view changes its size: the old picture", middle(top), "a04020")
    send(t="surface", **frames("two", 400, 300, "20a040"))
    send(t="present", id="g", buf=0)
    expect("then the new one", middle(top), "20a040")
    send(t="viewoff", id="g", surfaces=[])
    expect("the view is closed: nothing", middle(top), BACK)

    send(t="gpuwin", **frames("three", 300, 200, "000000"))
    first = windows()
    send(t="viewoff", id="g", surfaces=[], keep=True)
    send(t="gpuwin", **frames("four", 400, 300, "000000"))
    both = windows()
    expect("a window for the GPU, the same one at the next size", (len(first), len(both), len(set(both))), (1, 2, 1))
    send(t="viewoff", id="g", surfaces=[])
    send(t="gpuwin", **frames("five", 400, 300, "000000"))
    expect("closed and shown again: another", len(set(windows())), 2)
    p.stdin.close()
    p.wait(5)
print("keep-check: " + ("RED" if bad else "GREEN"))
sys.exit(1 if bad else 0)
