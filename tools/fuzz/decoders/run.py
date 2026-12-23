#!/usr/bin/env python3
"""Feeds damaged files to the std decoders and reports every trap, crash, hang or memory blow-up.

Usage: python3 tools/fuzz/decoders/run.py DRIVE SEEDS WORK KIND... [--count N] [--seed S]

DRIVE is `ail build tools/fuzz/decoders/drive.ail`; SEEDS is seeds.py's output. Each KIND
(a `drive` kind, such as png, png-anim or mp4) takes the seed files of its format (the part
before the "-"). Failing inputs stay in WORK/bad/.
"""
import glob, os, random, resource, shutil, subprocess, sys, threading, time, zlib

args = sys.argv[1:]


def opt(name, default):
    if name in args:
        i = args.index(name)
        v = int(args[i + 1])
        del args[i:i + 2]
        return v
    return default


COUNT = opt("--count", 2000)
SEED = opt("--seed", 1)
SECONDS = opt("--seconds", 20)
MEM_MB = opt("--mem", 4000)
drive, seeds, work, kinds = args[0], args[1], args[2], args[3:]
EXTREME = [0, 1, 2, 3, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0xFFFFFF, 0x7FFFFFFF, 0x80000000,
           0xFFFFFFFF, 0x7FFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF]


def fix_png(d):
    """Recomputes chunk CRCs, so that damage inside a chunk reaches the decoder."""
    at = 8
    while at + 12 <= len(d):
        n = int.from_bytes(d[at:at + 4], "big")
        if at + 12 + n > len(d):
            break
        d[at + 8 + n:at + 12 + n] = zlib.crc32(bytes(d[at + 4:at + 8 + n])).to_bytes(4, "big")
        at += 12 + n


def mutate(rng, src, others):
    d = bytearray(src)
    for _ in range(rng.choice([1, 1, 1, 2, 2, 3, 4, 8, 16])):
        if not d:
            d = bytearray(1)
        r = rng.random()
        p = rng.randrange(min(len(d), 400)) if rng.random() < 0.55 else rng.randrange(len(d))
        if r < 0.25:
            d[p] ^= 1 << rng.randrange(8)
        elif r < 0.37:
            d[p] = rng.randrange(256)
        elif r < 0.62:
            w = rng.choice([1, 2, 2, 4, 4, 4, 8])
            v = rng.choice(EXTREME + [len(d), len(d) - 1, rng.randrange(1 << (8 * w))])
            d[p:p + w] = (v % (1 << (8 * w))).to_bytes(w, rng.choice(["big", "little"]))
        elif r < 0.72:
            d = d[:max(1, p)]
        elif r < 0.80:
            del d[p:p + rng.choice([1, 2, 4, 8, 16, 188, 1000])]
        elif r < 0.88:
            n = rng.choice([1, 4, 8, 16, 64, 512])
            q = rng.randrange(len(d))
            d[p:p] = d[q:q + n] * rng.choice([1, 1, 4, 64])
        elif r < 0.94:
            o = rng.choice(others)
            q = rng.randrange(len(o)) if o else 0
            d[p:] = o[q:]
        else:
            n = rng.choice([4, 16, 64, 256])
            d[p:p + n] = bytes([rng.choice([0, 255, 0x80])]) * n
    return d


def rss_mb(pid):
    try:
        for line in open(f"/proc/{pid}/status"):
            if line.startswith("VmRSS:"):
                return int(line.split()[1]) // 1024
    except OSError:
        pass
    return 0


def run_batch(kind, files):
    """Runs the files; returns [(file, what)] failures."""
    failures = []
    while files:
        listing = f"{work}/{kind}/list"
        open(listing, "w").write("".join(f + "\n" for f in files))
        log = f"{work}/{kind}/log"
        with open(log, "wb") as err:
            p = subprocess.Popen([drive, kind, listing], stdout=subprocess.DEVNULL, stderr=err)
            seen, since, why = 0, time.time(), None
            while p.poll() is None:
                time.sleep(0.02)
                size = os.path.getsize(log)
                if size != seen:
                    seen, since = size, time.time()
                if time.time() - since > SECONDS:
                    why = f"hang: over {SECONDS} s"
                elif rss_mb(p.pid) > MEM_MB:
                    why = f"memory: over {MEM_MB} MB"
                if why:
                    p.kill()
                    p.wait()
        lines = open(log, errors="replace").read().split("\n")
        last = None
        for line in lines:
            if line.startswith("CASE "):
                last = line[5:]
            elif line.startswith("TRAP "):
                f = line.split()[1]
                failures.append((f, line[len(f) + 6:]))
        if "DONE" in lines and p.returncode == 0:
            break
        if last is None:
            sys.exit(f"{kind}: the driver did not start: {lines[:5]}")
        if why is None:
            tail = [l for l in lines if l and not l.startswith(("CASE ", "TRAP "))]
            why = f"died {p.returncode}: {' | '.join(tail[:4])}"
        failures.append((last, why))
        files = files[files.index(last) + 1:]
    return failures


for kind in kinds:
    fmt = kind.split("-")[0]
    srcs = sorted(glob.glob(f"{seeds}/{fmt}/*"))
    if not srcs:
        print(kind, ": no seeds")
        continue
    data = [open(s, "rb").read() for s in srcs]
    shutil.rmtree(f"{work}/{kind}", ignore_errors=True)
    os.makedirs(f"{work}/{kind}")
    os.makedirs(f"{work}/bad", exist_ok=True)
    rng = random.Random(f"{kind}/{SEED}")
    start = time.time()
    failures = run_batch(kind, srcs)
    for f, why in failures:
        print(f"  SEED FILE FAILS {f}: {why}", flush=True)
    done, found = 0, {}
    while done < COUNT:
        batch = []
        for i in range(done, min(done + 200, COUNT)):
            k = rng.randrange(len(srcs))
            d = mutate(rng, data[k], data)
            if fmt == "png" and rng.random() < 0.9:
                fix_png(d)
            f = f"{work}/{kind}/{i}"
            open(f, "wb").write(d)
            batch.append(f)
        for f, why in run_batch(kind, batch):
            # one kept file per message with the numbers taken out
            key = "".join(c for c in why if not c.isdigit())
            found[key] = found.get(key, 0) + 1
            if found[key] == 1:
                keep = f"{work}/bad/{kind}_{SEED}_{os.path.basename(f)}"
                shutil.copy(f, keep)
                print(f"  {keep} ({len(open(f, 'rb').read())} bytes): {why}", flush=True)
        for f in batch:
            os.remove(f)
        done += len(batch)
    print(f"{kind}: {done} cases, {sum(found.values())} failed, {time.time() - start:.0f} s", flush=True)
