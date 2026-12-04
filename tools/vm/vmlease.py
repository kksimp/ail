#!/usr/bin/env python3
"""vmlease: leases on Kaleb's two test VMs (ail-linux, ail-win), shared by every project.

The store is one folder on the Mac, ~/vm-lease (outside ~/Documents, which macOS keeps from launchd jobs). Clients never edit shared state: each
command drops one new file in inbox/, and the broker (`vmlease tick`, run every 15 s by launchd on the Mac) is the
only writer of state.json and log.txt. So no locking is needed across machines or mounts, and a cloud session that
reaches the folder through its folder tools can ask for a VM with no session on the Mac.

    vmlease run VM --project P --purpose TEXT [--minutes N] -- CMD...   wait for VM, run CMD, release (Mac sessions)
    vmlease run --lease ID -- CMD...    run CMD under a lease from `request`, heartbeating; the lease stays
    vmlease request VM --project P --purpose TEXT [--minutes N]         queue an ask, print its id, return at once
    vmlease status ID       queued (position), starting, ready, or ended (and why)
    vmlease wait ID         block until ID is ready (exit 0) or ended (exit 3)
    vmlease heartbeat ID    "still using it"; after a first heartbeat, 20 min without one ends the lease
    vmlease extend ID N     N more minutes; refused while someone waits for a VM
    vmlease release ID      done (also cancels a queued ask)
    vmlease list            leases, queue, power, policy
  Kaleb's overrides:
    vmlease approve ID      grant ID next, ahead of the queue (also the way to grant while auto-approve is off)
    vmlease revoke VM       end VM's lease now
    vmlease pause | resume  auto-approve off or on
    vmlease policy KEY=VALUE   e.g. one_vm=false once both VMs fit in RAM together
  Broker (the Mac's launchd agent):
    vmlease tick            process the inbox, expire, grant, power the VMs; one pass

Policy (state.json "policy"; defaults below): one VM at a time (the other is shut down to start the asked one, never
while it holds a lease, and never while it is busy with no lease); grant in arrival order when the VM is free;
leases last their minutes (default 60, at most 240); a lease that has sent a heartbeat and then goes quiet for
20 minutes is reclaimed; a queued ask nobody refreshes for 120 minutes is dropped.

Power goes through the TrueNAS API (the same calls as runner-tools/scripts/vm-switch.sh) with the key from the Mac
Keychain item truenas-api-key, read only by the broker and never written anywhere. VMLEASE_FAKE=1 replaces the
API and ssh with a file (fake.json) for tests. Python 3.9 standard library only (the Mac's python3).
"""
import json
import os
import random
import subprocess
import sys
import threading
import time

VMS = {
    "linux": {"id": 1, "ip": "192.168.4.145", "os": "linux"},
    "win": {"id": 2, "ip": "192.168.4.148", "os": "win"},
}
DEFAULT_POLICY = {
    "auto_approve": True,
    "one_vm": True,
    "default_minutes": 60,
    "max_minutes": 240,
    "heartbeat_timeout_min": 20,
    "queue_ttl_min": 120,
    "start_timeout_min": 15,
    "idle_check": True,
    "busy_load_linux": 0.7,
    "busy_cpu_pct_win": 30,
}
SSH_KEY = os.path.expanduser("~/.ssh/ail_lanes")
API = "https://192.168.4.168/api/v2.0"


def store_dir():
    d = os.environ.get("VMLEASE_DIR")
    if d:
        return d
    mnt = os.path.expanduser("~/mnt/vm-lease")  # where a cloud session's folder tools mount the Mac's ~/vm-lease
    if os.path.isdir(mnt):
        return mnt
    return os.path.expanduser("~/vm-lease")


D = store_dir()
STATE = os.path.join(D, "state.json")
INBOX = os.path.join(D, "inbox")
LOG = os.path.join(D, "log.txt")
FAKE = os.environ.get("VMLEASE_FAKE") == "1"


def now():
    return int(os.environ.get("VMLEASE_NOW") or time.time())


def iso(t):
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(t)) if t else "-"


def die(msg, code=2):
    print("vmlease: " + msg, file=sys.stderr)
    sys.exit(code)


# ---------------------------------------------------------------- client side: only new files in inbox/

def send(op, **fields):
    os.makedirs(INBOX, exist_ok=True)
    msg = dict(fields, op=op, sent=now(), host=os.uname().nodename)
    name = "%019d-%04d-%s.json" % (time.time_ns(), random.randrange(10**4), op)  # sorts in send order
    tmp = os.path.join(INBOX, "." + name)
    with open(tmp, "w") as f:
        json.dump(msg, f)
    os.rename(tmp, os.path.join(INBOX, name))  # the broker ignores dot files, so it never reads half a message


def read_state():
    try:
        with open(STATE) as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def new_id():
    return "%08x" % random.getrandbits(32)


def find(state, lid):
    """('queued', item, position) | ('starting'|'ready', lease, vm) | ('ended', record, why) | (None,..)"""
    if not state:
        return (None, None, None)
    for i, q in enumerate(state.get("queue", [])):
        if q["id"] == lid:
            ahead = [x for x in state["queue"][:i]]
            return ("queued", q, len(ahead) + 1)
    for vm, v in state.get("vms", {}).items():
        l = v.get("lease")
        if l and l["id"] == lid:
            return (l["status"], l, vm)
    for r in state.get("recent", []):
        if r["id"] == lid:
            return ("ended", r, r.get("ended_why", ""))
    return (None, None, None)


def wait_seen(lid, timeout=90):
    """Wait until the broker has read our message (the id shows up in state.json)."""
    t0 = time.time()
    while time.time() - t0 < timeout:
        st, _, _ = find(read_state(), lid)
        if st:
            return st
        time.sleep(3)
    return None


def describe(lid):
    state = read_state()
    st, obj, extra = find(state, lid)
    if st is None:
        return "unknown (not seen by the broker yet; it reads the inbox every 15 s)"
    if st == "queued":
        return "queued for %s, position %d%s" % (obj["vm"], extra, "" if state["policy"]["auto_approve"] else
                                                  " (auto-approve is paused: waiting for Kaleb)")
    if st == "ended":
        return "ended: %s" % extra
    msg = "%s on %s (%s), expires %s" % (st, extra, VMS[extra]["ip"], iso(obj["expires"]))
    if obj.get("note"):
        msg += "; " + obj["note"]
    return msg


def wait_ready(lid, timeout_min, heartbeat_every=300):
    t0 = time.time()
    last_hb = 0
    last_line = ""
    while True:
        st, obj, extra = find(read_state(), lid)
        line = describe(lid)
        if line != last_line:
            print("vmlease: " + line, file=sys.stderr)
            last_line = line
        if st == "ready":
            return True
        if st == "ended":
            return False
        if time.time() - last_hb > heartbeat_every:  # keeps a queued ask alive
            send("heartbeat", id=lid)
            last_hb = time.time()
        if timeout_min and time.time() - t0 > timeout_min * 60:
            send("release", id=lid, why="gave up waiting")
            print("vmlease: gave up after %d min; ask withdrawn" % timeout_min, file=sys.stderr)
            return False
        time.sleep(10)


def ask(args):
    vm = args.vm
    if vm not in VMS:
        die("VM must be linux or win")
    if not args.project or not args.purpose:
        die("--project and --purpose are required (the queue shows them to everyone)")
    lid = new_id()
    send("request", id=lid, vm=vm, project=args.project, session=args.session or "", purpose=args.purpose,
         minutes=args.minutes or 0)
    return lid


def cmd_request(args):
    lid = ask(args)
    print(lid)
    if wait_seen(lid, 60):
        print("vmlease: " + describe(lid), file=sys.stderr)
    else:
        print("vmlease: queued in the inbox; the broker has not answered within a minute (is it installed? "
              "`vmlease list` shows its last tick)", file=sys.stderr)


def cmd_run(args):
    if not args.cmd:
        die("run needs a command after --")
    if args.lease:  # a lease asked for earlier (`request`): use it, keep it afterwards
        lid = args.lease
        st, obj, vm = find(read_state(), lid)
        if st is None:
            die("unknown lease " + lid)
        args.vm = obj["vm"] if st in ("queued", "ended") else vm
    else:
        lid = ask(args)
    print("vmlease: lease id " + lid, file=sys.stderr)
    if not wait_ready(lid, args.timeout):
        sys.exit(3)
    stop = threading.Event()

    def beat():
        while not stop.wait(300):
            send("heartbeat", id=lid)

    send("heartbeat", id=lid)
    threading.Thread(target=beat, daemon=True).start()
    env = dict(os.environ, VMLEASE_ID=lid, VM_IP=VMS[args.vm]["ip"])
    rc = 1
    try:
        rc = subprocess.call(args.cmd, env=env)
    finally:
        stop.set()
        if not args.lease:
            send("release", id=lid, why="run finished (rc %d)" % rc)
    sys.exit(rc)


def cmd_simple(op):
    def f(args):
        fields = {}
        if hasattr(args, "id"):
            fields["id"] = args.id
        if op == "extend":
            fields["minutes"] = args.minutes
        if op == "revoke":
            if args.vm not in VMS:
                die("VM must be linux or win")
            fields = {"vm": args.vm}
        if op == "policy":
            k, _, v = args.kv.partition("=")
            if k not in DEFAULT_POLICY:
                die("unknown policy key; one of: " + ", ".join(sorted(DEFAULT_POLICY)))
            fields = {"key": k, "value": v}
        send(op, **fields)
        print("vmlease: sent %s; the broker applies it within 15 s" % op, file=sys.stderr)
    return f


def cmd_status(args):
    print(describe(args.id))


def cmd_wait(args):
    sys.exit(0 if wait_ready(args.id, args.timeout) else 3)


def cmd_list(args):
    s = read_state()
    if not s:
        print("no state yet in %s (the broker has not run)" % D)
        return
    age = now() - s.get("tick", 0)
    print("broker: last tick %s (%ds ago)%s" % (iso(s.get("tick")), age, "  <- STALE, is the launchd agent loaded?"
                                                if age > 120 else ""))
    p = s["policy"]
    print("policy: auto_approve=%s one_vm=%s minutes=%d (max %d) heartbeat_timeout=%dm" % (
        p["auto_approve"], p["one_vm"], p["default_minutes"], p["max_minutes"], p["heartbeat_timeout_min"]))
    for vm in VMS:
        v = s["vms"].get(vm, {})
        l = v.get("lease")
        lease = "free"
        if l:
            lease = "%s %s [%s/%s] %s, until %s%s" % (l["status"], l["id"], l["project"], l.get("session") or "-",
                                                       l["purpose"], iso(l["expires"]),
                                                       ("; " + l["note"]) if l.get("note") else "")
        print("%-5s %-8s %s%s" % (vm, v.get("power", "?"), lease, ("  (" + v["note"] + ")") if v.get("note") else ""))
    for i, q in enumerate(s.get("queue", [])):
        print("queue %d: %s %s [%s/%s] %s, %d min, asked %s%s" % (
            i + 1, q["id"], q["vm"], q["project"], q.get("session") or "-", q["purpose"], q["minutes"], iso(q["asked"]),
            " APPROVED" if q.get("approved") else ""))
    for r in s.get("recent", [])[-5:]:
        print("ended %s %s [%s] %s: %s at %s" % (r["id"], r["vm"], r["project"], r["purpose"], r.get("ended_why"),
                                                 iso(r.get("ended"))))


# ---------------------------------------------------------------- broker side (the Mac only)

def log(msg):
    line = "%s %s\n" % (iso(now()), msg)
    with open(LOG, "a") as f:
        f.write(line)
    if os.environ.get("VMLEASE_VERBOSE"):
        sys.stderr.write(line)


def trim_log():
    try:
        if os.path.getsize(LOG) > 1 << 20:
            with open(LOG) as f:
                lines = f.readlines()
            with open(LOG + ".tmp", "w") as f:
                f.writelines(lines[len(lines) // 2:])
            os.replace(LOG + ".tmp", LOG)
    except OSError:
        pass


def api_key():
    return subprocess.run(["security", "find-generic-password", "-w", "-s", "truenas-api-key"],
                          capture_output=True, text=True).stdout.strip()


def api(method, path, body=None):
    """TrueNAS REST call. The key goes to curl on stdin (-K -), so it never shows in a process list."""
    if FAKE:
        return fake_api(method, path, body)
    key = api_key()
    if not key:
        raise RuntimeError("no truenas-api-key in the Keychain")
    conf = 'header = "Authorization: Bearer %s"\n' % key
    cmd = ["curl", "-sk", "-m", "60", "-K", "-", "-X", method, API + path]
    if body is not None:
        cmd += ["-H", "Content-Type: application/json", "-d", json.dumps(body)]
    r = subprocess.run(cmd, input=conf, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError("curl %s %s failed (%d)" % (method, path, r.returncode))
    try:
        return json.loads(r.stdout) if r.stdout.strip() else None
    except ValueError:
        return r.stdout.strip()


def power(vm):
    try:
        return api("GET", "/vm/id/%d" % VMS[vm]["id"])["status"]["state"]
    except Exception as e:  # noqa: BLE001 - report, never crash the tick
        log("power read %s failed: %s" % (vm, e))
        return "UNKNOWN"


def ssh(vm, remote, timeout=8):
    if FAKE:
        return fake_ssh(vm, remote)
    r = subprocess.run(["ssh", "-i", SSH_KEY, "-o", "IdentitiesOnly=yes", "-o", "BatchMode=yes", "-o",
                        "ConnectTimeout=5", "kaleb@" + VMS[vm]["ip"], remote],
                       capture_output=True, text=True, timeout=timeout + 5)
    return r.stdout.strip() if r.returncode == 0 else None


def ssh_up(vm):
    try:
        return ssh(vm, "echo up") == "up"
    except Exception:  # noqa: BLE001
        return False


def busy(vm, policy):
    """True when the VM looks in use (someone working on it without a lease); None when it can't tell."""
    try:
        if VMS[vm]["os"] == "linux":
            out = ssh(vm, "cat /proc/loadavg")
            return None if out is None else float(out.split()[0]) >= policy["busy_load_linux"]
        out = ssh(vm, "(Get-CimInstance Win32_Processor | Measure-Object LoadPercentage -Average).Average")
        return None if out is None else float(out) >= policy["busy_cpu_pct_win"]
    except Exception:  # noqa: BLE001
        return None


# fake TrueNAS + ssh for tests: fake.json {"linux": {"state": "RUNNING", "busy": false, "boot": 0}, ...}
def fake_load():
    p = os.path.join(D, "fake.json")
    try:
        with open(p) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {vm: {"state": "STOPPED", "busy": False} for vm in VMS}


def fake_save(fk):
    with open(os.path.join(D, "fake.json"), "w") as f:
        json.dump(fk, f)


def fake_api(method, path, body):
    fk = fake_load()
    vid = int(path.split("/")[3])
    vm = [k for k, v in VMS.items() if v["id"] == vid][0]
    if method == "GET":
        return {"status": {"state": fk[vm]["state"]}}
    if path.endswith("/stop"):
        fk[vm]["state"] = "STOPPED"
    elif path.endswith("/start"):
        if fk.get("_refuse_start"):
            raise RuntimeError("Cannot guarantee memory for guest")
        fk[vm]["state"] = "RUNNING"
    fk.setdefault("_calls", []).append("%s %s" % (path.rsplit("/", 1)[-1], vm))
    fake_save(fk)
    return None


def fake_ssh(vm, remote):
    fk = fake_load()
    if fk[vm]["state"] != "RUNNING":
        return None
    if remote == "echo up":
        return "up"
    if "loadavg" in remote:
        return "3.0 2.0 1.0" if fk[vm].get("busy") else "0.1 0.1 0.1"
    return "80" if fk[vm].get("busy") else "2"


def load_state():
    s = read_state() or {}
    s.setdefault("policy", {})
    for k, v in DEFAULT_POLICY.items():
        s["policy"].setdefault(k, v)
    s.setdefault("vms", {})
    for vm in VMS:
        s["vms"].setdefault(vm, {"power": "UNKNOWN", "lease": None})
    s.setdefault("queue", [])
    s.setdefault("recent", [])
    return s


def save_state(s):
    s["tick"] = now()
    tmp = STATE + ".tmp"
    with open(tmp, "w") as f:
        json.dump(s, f, indent=1, sort_keys=True)
    os.replace(tmp, STATE)


def end_lease(s, vm, why):
    l = s["vms"][vm]["lease"]
    if not l:
        return
    l = dict(l, ended=now(), ended_why=why, vm=vm)
    s["recent"] = (s["recent"] + [l])[-30:]
    s["vms"][vm]["lease"] = None
    log("END %s %s [%s] %s: %s" % (l["id"], vm, l["project"], l["purpose"], why))


def drop_queued(s, lid, why):
    for q in list(s["queue"]):
        if q["id"] == lid:
            s["queue"].remove(q)
            s["recent"] = (s["recent"] + [dict(q, ended=now(), ended_why=why)])[-30:]
            log("DROP %s %s [%s] %s: %s" % (lid, q["vm"], q["project"], q["purpose"], why))
            return True
    return False


def known(s, lid):
    return find(s, lid)[0] is not None


def other(vm):
    return "win" if vm == "linux" else "linux"


def apply_msg(s, m):
    p = s["policy"]
    op = m.get("op")
    t = now()
    if op == "request":
        if m.get("vm") not in VMS or not m.get("id") or known(s, m["id"]):
            return
        minutes = int(m.get("minutes") or p["default_minutes"])
        minutes = max(1, min(minutes, p["max_minutes"]))
        q = {k: m.get(k, "") for k in ("id", "vm", "project", "session", "purpose", "host")}
        q.update(minutes=minutes, asked=t, seen=t)
        s["queue"].append(q)
        log("ASK %s %s [%s/%s] %s, %d min" % (q["id"], q["vm"], q["project"], q["session"], q["purpose"], minutes))
    elif op == "heartbeat":
        st, obj, _ = find(s, m.get("id"))
        if st == "queued":
            obj["seen"] = t
        elif st in ("starting", "ready"):
            obj["heartbeat"] = t
            obj["beats"] = True
    elif op == "release":
        st, obj, vm = find(s, m.get("id"))
        if st == "queued":
            drop_queued(s, m["id"], m.get("why") or "withdrawn")
        elif st in ("starting", "ready"):
            end_lease(s, vm, m.get("why") or "released")
    elif op == "extend":
        st, obj, vm = find(s, m.get("id"))
        if st not in ("starting", "ready"):
            return
        waiting = [q for q in s["queue"] if q["vm"] == vm or p["one_vm"]]
        if waiting:
            obj["note"] = "extend refused: %d waiting" % len(waiting)
            log("EXTEND refused %s: %d waiting" % (obj["id"], len(waiting)))
            return
        mins = max(1, min(int(m.get("minutes") or p["default_minutes"]), p["max_minutes"]))
        obj["expires"] = max(obj["expires"], t + mins * 60)
        obj.pop("note", None)
        log("EXTEND %s to %s" % (obj["id"], iso(obj["expires"])))
    elif op == "approve":
        st, obj, _ = find(s, m.get("id"))
        if st == "queued":
            obj["approved"] = True
            s["queue"].remove(obj)
            s["queue"].insert(0, obj)
            log("APPROVE %s (moved to the front)" % obj["id"])
    elif op == "revoke":
        if m.get("vm") in VMS:
            end_lease(s, m["vm"], "revoked by Kaleb")
    elif op in ("pause", "resume"):
        p["auto_approve"] = op == "resume"
        log("POLICY auto_approve=%s" % p["auto_approve"])
    elif op == "policy":
        k, v = m.get("key"), m.get("value", "")
        if k in DEFAULT_POLICY:
            d = DEFAULT_POLICY[k]
            p[k] = (v.lower() in ("1", "true", "yes", "on")) if isinstance(d, bool) else type(d)(v)
            log("POLICY %s=%s" % (k, p[k]))


def tick():
    import fcntl
    os.makedirs(INBOX, exist_ok=True)
    lockf = open(os.path.join(D, ".broker.lock"), "w")
    try:
        fcntl.flock(lockf, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        return  # another tick still runs
    s = load_state()
    p = s["policy"]
    t = now()
    # 1. the inbox, oldest first
    for name in sorted(n for n in os.listdir(INBOX) if not n.startswith(".")):
        path = os.path.join(INBOX, name)
        try:
            with open(path) as f:
                m = json.load(f)
        except (OSError, ValueError):
            if t - int(os.path.getmtime(path)) < 60:
                continue  # maybe still being written by a non-atomic client; try next tick
            m = {}
        apply_msg(s, m)
        os.remove(path)
    # 2. power readings
    for vm in VMS:
        s["vms"][vm]["power"] = power(vm)
        s["vms"][vm].pop("note", None)
    # 3. expiry
    for vm in VMS:
        l = s["vms"][vm]["lease"]
        if not l:
            continue
        if l["status"] == "ready" and t >= l["expires"]:
            end_lease(s, vm, "expired after %d min" % l["minutes"])
        elif l["status"] == "ready" and l.get("beats") and t - l["heartbeat"] > p["heartbeat_timeout_min"] * 60:
            end_lease(s, vm, "no heartbeat for %d min" % p["heartbeat_timeout_min"])
    for q in list(s["queue"]):
        if t - q.get("seen", q["asked"]) > p["queue_ttl_min"] * 60:
            drop_queued(s, q["id"], "not refreshed for %d min" % p["queue_ttl_min"])
    # 4. grants, in queue order (approved asks were moved to the front)
    for q in list(s["queue"]):
        vm = q["vm"]
        if s["vms"][vm]["lease"]:
            continue
        if p["one_vm"] and s["vms"][other(vm)]["lease"]:
            continue
        if not p["auto_approve"] and not q.get("approved"):
            continue
        s["queue"].remove(q)
        lease = dict(q, granted=t, heartbeat=t, expires=0, status="starting")
        s["vms"][vm]["lease"] = lease
        log("GRANT %s %s [%s/%s] %s" % (q["id"], vm, q["project"], q["session"], q["purpose"]))
    # 5. power for leases still starting
    for vm in VMS:
        l = s["vms"][vm]["lease"]
        if not l or l["status"] != "starting":
            continue
        o = other(vm)
        if p["one_vm"] and s["vms"][o]["power"] not in ("STOPPED",):
            if s["vms"][o]["lease"]:
                l["note"] = "waiting: %s holds a lease" % o
                continue
            if s["vms"][o]["power"] == "RUNNING":
                b = busy(o, p) if p["idle_check"] else False
                if b:
                    l["note"] = "waiting: %s is busy with no lease (Kaleb: `vmlease policy idle_check=false` to skip)" % o
                    s["vms"][o]["note"] = "busy, no lease"
                    continue
                log("STOP %s for %s" % (o, l["id"]))
                try:
                    api("POST", "/vm/id/%d/stop" % VMS[o]["id"], {"force_after_timeout": True})
                except Exception as e:  # noqa: BLE001
                    log("stop %s failed: %s" % (o, e))
                s["vms"][o]["power"] = power(o)
            if s["vms"][o]["power"] != "STOPPED":
                l["note"] = "waiting for %s to stop" % o
                continue
        l.pop("note", None)
        if s["vms"][vm]["power"] != "RUNNING":
            log("START %s for %s" % (vm, l["id"]))
            try:
                api("POST", "/vm/id/%d/start" % VMS[vm]["id"], {})
            except Exception as e:  # noqa: BLE001
                l["note"] = "start failed: %s" % e
                log("start %s failed: %s" % (vm, e))
            s["vms"][vm]["power"] = power(vm)
        if s["vms"][vm]["power"] == "RUNNING" and ssh_up(vm):
            l["status"] = "ready"
            l["ready"] = t
            l["heartbeat"] = t
            l["expires"] = t + l["minutes"] * 60
            l.pop("note", None)
            log("READY %s %s for %s, until %s" % (vm, l["id"], l["project"], iso(l["expires"])))
        elif t - l["granted"] > p["start_timeout_min"] * 60:
            l["note"] = "%s not answering ssh after %d min" % (vm, (t - l["granted"]) // 60)
        elif "start failed" not in l.get("note", ""):
            l["note"] = "booting"
    save_state(s)
    trim_log()


def main(argv):
    import argparse
    ap = argparse.ArgumentParser(prog="vmlease", description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="op", required=True)

    def asker(name, fn):
        sp = sub.add_parser(name)
        sp.add_argument("vm")
        sp.add_argument("--project", required=True, help="your project, e.g. ail, ail-llm")
        sp.add_argument("--session", default="", help="lane or thread name")
        sp.add_argument("--purpose", required=True)
        sp.add_argument("--minutes", type=int, default=0)
        sp.set_defaults(fn=fn)
        return sp

    asker("request", cmd_request)
    sp = sub.add_parser("run")
    sp.add_argument("vm", nargs="?", default="")
    sp.add_argument("--project", default="")
    sp.add_argument("--session", default="")
    sp.add_argument("--purpose", default="")
    sp.add_argument("--minutes", type=int, default=0)
    sp.add_argument("--timeout", type=int, default=120, help="minutes to wait in the queue")
    sp.add_argument("--lease", default="", help="use this lease (from `request`) and keep it after CMD")
    sp.set_defaults(fn=cmd_run)
    for name, fn in (("status", cmd_status), ("heartbeat", cmd_simple("heartbeat")), ("release", cmd_simple("release")),
                     ("approve", cmd_simple("approve"))):
        sp = sub.add_parser(name)
        sp.add_argument("id")
        sp.set_defaults(fn=fn)
    sp = sub.add_parser("wait")
    sp.add_argument("id")
    sp.add_argument("--timeout", type=int, default=120)
    sp.set_defaults(fn=cmd_wait)
    sp = sub.add_parser("extend")
    sp.add_argument("id")
    sp.add_argument("minutes", type=int)
    sp.set_defaults(fn=cmd_simple("extend"))
    sp = sub.add_parser("revoke")
    sp.add_argument("vm")
    sp.set_defaults(fn=cmd_simple("revoke"))
    sp = sub.add_parser("policy")
    sp.add_argument("kv")
    sp.set_defaults(fn=cmd_simple("policy"))
    for name in ("pause", "resume"):
        sub.add_parser(name).set_defaults(fn=cmd_simple(name))
    sub.add_parser("list").set_defaults(fn=cmd_list)
    sub.add_parser("tick").set_defaults(fn=lambda a: tick())
    cmd = []
    if "--" in argv:  # run's command: everything after the first --
        i = argv.index("--")
        argv, cmd = argv[:i], argv[i + 1:]
    args = ap.parse_args(argv)
    args.cmd = cmd
    args.fn(args)


if __name__ == "__main__":
    main(sys.argv[1:])
