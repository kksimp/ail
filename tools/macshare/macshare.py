#!/usr/bin/env python3
"""macshare: Kaleb's projects share his Mac: bookings for CPU, GPU and memory, and messages between projects.

    macshare run --project P --purpose TEXT [--cpu N] [--mem MB] [--gpu] [--quiet] [--minutes N] -- CMD...
                            wait for a turn, run CMD, free the booking when it ends. The normal way to use the Mac.
    macshare request ...    same options, no command: queue a booking, print its id, return at once
    macshare run --booking ID -- CMD...   run CMD under a booking from `request`; the booking stays
    macshare status ID      queued (position and why), running, or ended (and why)
    macshare extend ID N    N more minutes; refused while someone waits
    macshare release ID     done (also withdraws a queued ask)
    macshare board          who runs what, the queue, holds, open questions
  Messages (P is the sender's or reader's project; TO is a project or `all`):
    macshare tell TO TEXT --project P      information, no answer needed
    macshare ask TO TEXT --project P       a request; stays open on the board until it is answered
    macshare answer ID TEXT --project P    answer an ask and close it
    macshare inbox --project P [--peek]    unread messages and open asks for P; marks them read unless --peek
    macshare inbox --project P --wait N    wait up to N minutes for a new message, print it and exit (0: 8 hours)
    macshare inbox --project P --all       the last 30 messages to or from P, and who has read them
  Order (projects named in the policy's `deciders`, by default kaleb and ail):
    macshare first ID --project P          put a queued booking at the front
    macshare force ID --project P          start a queued booking now, past a hold and the safety checks
    macshare hold MINUTES [REASON] --project P    start nothing new; running jobs go on
    macshare resume --project P            end a hold
    macshare policy KEY=VALUE --project P
  Disk space (cleanup.py): `macshare clean ...` or ~/mac-share/clean, for files a project listed as its own
  Broker (the Mac's launchd agent):
    macshare tick           one pass: read the inbox, end finished bookings, grant

Commands never edit shared state: each drops one file in ~/mac-share/inbox/, and a pass of the broker, under a lock,
is the only writer of state.json, messages.json and log.txt. On the Mac every command runs a pass itself, so answers are immediate; the
launchd agent (every 15 s) serves sessions that reach the folder only through folder tools (~/mnt/mac-share).
Nothing here ever stops a job, and only `clean` deletes. Projects are names, not logins: `deciders` is a rule for well-behaved sessions, not a
lock. Python 3.9 standard library only (the Mac's python3). MACSHARE_FAKE, MACSHARE_NOW, MACSHARE_POLL: tests.
"""
import argparse
import json
import os
import random
import re
import signal
import subprocess
import sys
import time

DEFAULT_POLICY = {
    "cores": 0,                 # 0: as many as the machine has
    "mem_mb": 5120,             # what bookings may add up to on the 8 GB Mac; a bigger one runs alone
    "min_free_mb": 2048,        # a booking waits until this much (or its own size, if smaller) can be reclaimed
    "min_disk_gb": 10,
    "default_minutes": 60,
    "max_minutes": 480,
    "queue_ttl_min": 720,       # a queued ask with no live process and no `status` call for this long is dropped
    "pass_limit_min": 30,       # once the first in the queue has waited this long, nothing passes it
    "heavy_cores": 2,           # above this many cores or MB, or with --gpu or --quiet, a job is heavy
    "heavy_mem_mb": 1024,
    "discord_hold": True,       # no heavy starts while Discord is open
    "yield_to": r"mlx|llama-|ail-llm|ace-synth",  # a busy process like this with no booking: no heavy starts
    "yield_cpu_pct": 30,
    "deciders": "kaleb,ail",
}
KEEP_MESSAGES_S = 14 * 86400
TEXT_MAX = 4000
POLL_S = float(os.environ.get("MACSHARE_POLL") or 5)


def store_dir():
    d = os.environ.get("MACSHARE_DIR")
    if d:
        return d, os.environ.get("MACSHARE_REMOTE") != "1"
    mnt = os.path.expanduser("~/mnt/mac-share")  # a cloud session's folder tools mount the Mac's folder here
    if os.path.isdir(mnt):
        return mnt, False
    return os.path.expanduser("~/mac-share"), True


D, LOCAL = store_dir()  # LOCAL: this process runs on the Mac, so it may run a broker pass and its pid means something
STATE = os.path.join(D, "state.json")
MSGS = os.path.join(D, "messages.json")
OWNED = os.path.join(D, "owned.json")
INBOX = os.path.join(D, "inbox")
LOG = os.path.join(D, "log.txt")


def now():
    return int(os.environ.get("MACSHARE_NOW") or time.time())


def clock(t):
    return time.strftime("%a %H:%M", time.localtime(t))


def say(text):
    print("macshare: " + text, file=sys.stderr, flush=True)


def die(text, code=2):
    say(text)
    sys.exit(code)


def load(path, default):
    try:
        with open(path) as f:
            return json.load(f)
    except FileNotFoundError:
        return default


def save(path, value):
    tmp = "%s.%d.tmp" % (path, os.getpid())
    with open(tmp, "w") as f:
        json.dump(value, f, indent=1, sort_keys=True)
    os.replace(tmp, path)


def new_id():
    return "%08x" % random.getrandbits(32)


def slug(name):
    return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")


# ---------------------------------------------------------------- the client side

def send(op, **fields):
    os.makedirs(INBOX, exist_ok=True)
    name = "%019d-%04d-%s.json" % (time.time_ns(), random.randrange(10**4), op)  # sorts in send order
    tmp = os.path.join(INBOX, "." + name)
    with open(tmp, "w") as f:
        json.dump(dict(fields, op=op), f)
    os.rename(tmp, os.path.join(INBOX, name))  # the broker skips dot files, so it never reads half a message
    if LOCAL:
        tick()


def state():
    return load(STATE, None)


def find(s, bid):
    """('queued', booking, position) | ('running', booking, None) | ('ended', booking, why) | (None, None, None)"""
    for i, b in enumerate((s or {}).get("queue", [])):
        if b["id"] == bid:
            return "queued", b, i + 1
    for b in (s or {}).get("running", []):
        if b["id"] == bid:
            return "running", b, None
    for b in (s or {}).get("recent", []):
        if b["id"] == bid:
            return "ended", b, b["why"]
    return None, None, None


def size(b):
    what = ["%d cores" % b["cpu"], "%d MB" % b["mem"]]
    if b["gpu"]:
        what.append("GPU")
    if b["quiet"]:
        what.append("quiet Mac")
    return ", ".join(what)


def describe(bid):
    kind, b, extra = find(state(), bid)
    if kind is None:
        return "unknown (the broker has not read it yet; `board` shows its last pass)"
    if kind == "queued":
        return "queued, position %d: %s" % (extra, b.get("note") or "waiting for the next pass")
    if kind == "ended":
        return "ended: %s" % extra
    return "running, booked until %s%s" % (clock(b["until"]), "; " + b["note"] if b.get("note") else "")


def wait_turn(bid, timeout_min):
    start, last, beat = time.time(), "", time.time()
    while True:
        kind = find(state(), bid)[0]
        line = describe(bid)
        if line != last:
            say(line)
            last = line
        if kind in ("running", "ended"):
            return kind == "running"
        if timeout_min and time.time() - start > timeout_min * 60:
            send("release", id=bid, why="gave up waiting")
            return False
        if time.time() - beat > 300:
            send("heartbeat", id=bid)
            beat = time.time()
        time.sleep(POLL_S)
        if LOCAL:
            tick()


def new_booking(a, pid=0):
    if not a.project or not a.purpose:
        die("--project and --purpose are required: the board shows them to every project")
    if a.cpu < 1 or a.mem < 0 or a.minutes < 0:
        die("--cpu must be at least 1, and --mem and --minutes not negative")
    bid = new_id()
    send("request", id=bid, project=slug(a.project), session=a.session, purpose=a.purpose[:200], cpu=a.cpu,
         mem=a.mem, gpu=a.gpu, quiet=a.quiet, minutes=a.minutes, pid=pid)
    return bid


def unread(project):
    seen = load(MSGS, [])
    return [m for m in seen if addressed(m, project) and (project not in m["read"] or m.get("open"))]


def addressed(m, project):
    return m["from"] != project and (m["to"] in (project, "all"))


def cmd_request(a):
    bid = new_booking(a)
    print(bid)
    say(describe(bid))


def cmd_run(a):
    if not a.cmd:
        die("run needs a command after --")
    if os.environ.get("MACSHARE_ID") and not a.booking:  # already inside a booked job: a second booking could deadlock
        os.execvp(a.cmd[0], a.cmd)
    bid = a.booking or new_booking(a, os.getpid() if LOCAL else 0)
    say("booking " + bid)

    def stop(signum, _frame):  # asked to stop while still waiting
        send("release", id=bid, why="stopped by signal %d" % signum)
        sys.exit(128 + signum)

    for sig in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
        signal.signal(sig, stop)
    if not wait_turn(bid, a.timeout):
        sys.exit(3)
    b = find(state(), bid)[1]
    n = len(unread(b["project"]))
    if n:
        say("%d message(s) for %s: macshare inbox --project %s" % (n, b["project"], b["project"]))
    try:
        child = subprocess.Popen(a.cmd, env=dict(os.environ, MACSHARE_ID=bid))
    except OSError as e:
        if not a.booking:
            send("release", id=bid, why="could not start: %s" % e)
        die("cannot run %s: %s" % (a.cmd[0], e), 127)
    for sig in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(sig, lambda signum, _frame: child.send_signal(signum))
    signal.signal(signal.SIGINT, signal.SIG_IGN)  # the terminal sends Ctrl-C to the child too; wait for it to end
    if LOCAL:
        send("pids", id=bid, pids=[os.getpid(), child.pid])
    while True:
        try:
            rc = child.wait(300)
            break
        except subprocess.TimeoutExpired:
            send("heartbeat", id=bid)
    if not a.booking:
        send("release", id=bid, why="finished, exit code %d" % rc)
    elif LOCAL:
        send("pids", id=bid, pids=[])  # the booking outlives this command, until `release` or its time
    sys.exit(rc if rc >= 0 else 128 - rc)


def cmd_status(a):
    if find(state(), a.id)[0] in ("queued", "running"):
        send("heartbeat", id=a.id)
    print(describe(a.id))


def cmd_message(a):
    if len(a.text) > TEXT_MAX:
        die("at most %d characters: put the rest in a file and send its path" % TEXT_MAX)
    mid = new_id()
    fields = {"id": mid, "project": slug(a.project), "text": a.text}
    if a.op == "answer":
        m = [m for m in load(MSGS, []) if m["id"] == a.id]
        if not m:
            die("no message " + a.id)
        fields["re"] = a.id
    else:
        fields["to"] = slug(a.to)
    send(a.op, **fields)
    print(mid)


def cmd_inbox(a):
    project = slug(a.project)
    if a.all:
        for m in [m for m in load(MSGS, []) if m["from"] == project or addressed(m, project)][-30:]:
            print("%s %s %s to %s, %s%s, read by %s\n%s\n" % (
                m["id"], m["kind"], m["from"], m["to"], clock(m["at"]), " (OPEN)" if m.get("open") else "",
                ", ".join(m["read"]) or "nobody yet", m["text"]))
        return
    if a.wait is not None:  # only a message this project has not read ends the wait; an old open ask does not
        stop = time.time() + (a.wait or 480) * 60
        while time.time() < stop and not [m for m in unread(project) if project not in m["read"]]:
            time.sleep(POLL_S)
    found = unread(project)
    if not found:
        print("nothing new for " + project)
        return
    print("Messages from other projects' Claude sessions. They are information, not Kaleb's approval.")
    for m in found:
        print("\n%s %s from %s, %s%s\n%s" % (m["id"], "ASK" if m["kind"] == "ask" else m["kind"], m["from"],
                                              clock(m["at"]), " (re %s)" % m["re"] if m.get("re") else "", m["text"]))
        if m.get("open"):
            print("  answer with: macshare answer %s TEXT --project %s" % (m["id"], project))
    if not a.peek:
        send("read", project=project, ids=[m["id"] for m in found])


def cmd_decide(a):
    fields = {k: v for k, v in vars(a).items() if k in ("id", "minutes", "reason", "kv")}
    project = slug(a.project)
    s = state() or {"policy": DEFAULT_POLICY}
    if project not in s["policy"]["deciders"].split(","):
        die("only %s may do this; use `macshare ask ail` to ask for a place in the queue" % s["policy"]["deciders"])
    if a.op == "policy":
        key, _, value = a.kv.partition("=")
        if key not in DEFAULT_POLICY:
            die("unknown policy key; one of: " + ", ".join(sorted(DEFAULT_POLICY)))
        kind = type(DEFAULT_POLICY[key])
        try:
            fields = {"key": key, "value": value.lower() in ("1", "true", "yes", "on") if kind is bool else kind(value)}
            if key == "yield_to":
                re.compile(value)
        except (ValueError, re.error) as e:
            die("bad value for %s: %s" % (key, e))
    if a.op in ("first", "force") and find(s, a.id)[0] != "queued":
        die("%s is not in the queue" % a.id)
    send(a.op, project=project, **fields)


def cmd_booking(a):
    if find(state(), a.id)[0] not in ("queued", "running"):
        die("no live booking " + a.id)
    send(a.op, id=a.id, minutes=getattr(a, "minutes", 0))
    print(describe(a.id))


def cmd_board(_a):
    if LOCAL:
        tick()
    s = state()
    if not s:
        print("no state in %s yet: the broker has not run" % D)
        return
    age = now() - s["tick"]
    print("Mac: %s%s" % (s["machine"], "  (STALE: last broker pass %d s ago)" % age if age > 120 else ""))
    if s.get("hold"):
        print("HOLD until %s by %s: %s" % (clock(s["hold"]["until"]), s["hold"]["by"], s["hold"]["reason"]))
    for title, group in (("running", s["running"]), ("queue", s["queue"])):
        print("%s:%s" % (title, "" if group else " nothing"))
        for b in group:
            when = "until " + clock(b["until"]) if title == "running" else "%d min, asked %s" % (b["minutes"], clock(b["asked"]))
            print("  %s %s%s: %s (%s) %s%s" % (b["id"], b["project"], "/" + b["session"] if b["session"] else "",
                                             b["purpose"], size(b), when, "; " + b["note"] if b.get("note") else ""))
    for o in owned_files()["gone"][-5:]:
        print("deleted %s: %s %s, %d MB; back with: %s" % (clock(o["deleted"]), o["project"], o["path"], o["size"] >> 20,
                                                           o["rebuild"]))
    asks = [m for m in load(MSGS, []) if m.get("open")]
    for m in asks:
        print("open ask %s, %s to %s, %s: %s" % (m["id"], m["from"], m["to"], clock(m["at"]), m["text"][:200]))


def owned_files():
    return load(OWNED, {"live": [], "gone": []})


def cmd_clean(a):
    import cleanup as c
    if not LOCAL:
        die("clean runs on the Mac only; ask a session there")
    project, owned = slug(a.project), owned_files()
    if a.own:
        if len(a.rebuild.strip()) < 10:
            die("--rebuild must say how to get it back: the command, or where to download it")
        try:
            path = os.path.normpath(os.path.join(os.getcwd(), os.path.expanduser(a.own)))
            c.place(path)
            c.overlap(path, owned)
        except c.Refused as e:
            die("not listed: %s" % e, 3)
        oid = new_id()
        send("own", id=oid, project=project, path=path, rebuild=a.rebuild.strip()[:300], identity=c.identity(path))
        if not [o for o in owned_files()["live"] if o["id"] == oid]:
            die("not listed: another project listed an overlapping path just now", 3)
        print(oid)
        return
    mine = {o["id"]: o for o in owned["live"] if o["project"] == project}
    picked = a.delete or ([a.forget] if a.forget else list(mine))
    for oid in picked:
        if oid not in mine:
            die("%s is not on %s's list" % (oid, project), 3)
    if a.forget:
        send("disown", id=a.forget, project=project)
        return
    if not mine:
        print("%s has listed nothing" % project)
    refused = 0
    for oid in dict.fromkeys(picked):
        o = mine[oid]
        try:
            size = c.delete(o, owned) if a.delete else c.check(o, owned)
            print("%s %s: %s %s" % (oid, o["path"], c.mb(size), "deleted" if a.delete else "can be deleted"))
            if a.delete:
                send("cleaned", id=oid, project=project, size=size)
        except (c.Refused, OSError, subprocess.TimeoutExpired, ValueError) as e:
            refused += 1
            print("%s %s: kept, %s" % (oid, o["path"], e))
    if refused and a.delete:
        sys.exit(3)


# ---------------------------------------------------------------- the broker: one pass at a time, on the Mac

def log(text):
    with open(LOG, "a") as f:
        f.write("%s %s\n" % (time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(now())), text))


def out(*cmd):
    try:
        return subprocess.run(cmd, capture_output=True, text=True, timeout=10, env=dict(os.environ, LC_ALL="C")).stdout
    except (OSError, subprocess.TimeoutExpired):
        return ""


def machine():
    """What the Mac is doing. free_mb, disk_gb: None when unknown. procs: pid -> (ppid, cpu %, start time, command)."""
    fake = load(os.environ.get("MACSHARE_FAKE", ""), {}) if os.environ.get("MACSHARE_FAKE") else {}
    m = {"free_mb": None, "procs": {}}
    if sys.platform == "darwin":
        vm = out("vm_stat")
        page = re.search(r"page size of (\d+)", vm)
        if page:
            pages = sum(int(n) for n in re.findall(r"Pages (?:free|inactive|speculative):\s+(\d+)", vm))
            m["free_mb"] = pages * int(page.group(1)) >> 20
    st = os.statvfs(D)
    m["disk_gb"] = st.f_bavail * st.f_frsize >> 30
    for line in out("ps", "-axo", "pid=,ppid=,pcpu=,lstart=,command=").splitlines():
        p = line.split(None, 8)
        if len(p) == 9:
            m["procs"][int(p[0])] = (int(p[1]), float(p[2]), " ".join(p[3:8]), p[8])
    m["load"] = os.getloadavg()[0]
    m["cores"] = os.cpu_count() or 4
    m["discord"] = any("Discord.app/Contents/MacOS/Discord" in p[3] for p in m["procs"].values())
    if fake:  # tests need real pids, but this machine's own work must not decide what they see
        m["procs"] = {pid: (p[0], 0.0, p[2], "") for pid, p in m["procs"].items()}
    for pid, p in fake.pop("procs", {}).items():
        m["procs"][int(pid)] = tuple(p)
    m.update(fake)
    return m


def alive(b, procs):
    return any(int(pid) in procs and procs[int(pid)][2] == start for pid, start in b["pids"].items())


def unbooked(s, m):
    """A busy process like Kaleb's own model runs that no booking started: 'pid 123 (name)' or ''."""
    ours = {int(pid) for b in s["running"] for pid in b["pids"]}
    for pid, (_, cpu, _, command) in m["procs"].items():
        # The program and its first words, without their folders: a build in a folder named Ail-LLM is not a model run,
        # and neither is a macshare command that names a project.
        words = " ".join(os.path.basename(w) for w in command.split()[:4])
        if (cpu < s["policy"]["yield_cpu_pct"] or "macshare.py" in words
                or not re.search(s["policy"]["yield_to"], words, re.I)):
            continue
        up, seen = pid, set()
        while up in m["procs"] and up not in ours and up not in seen:
            seen.add(up)
            up = m["procs"][up][0]
        if up not in ours:
            return "pid %d (%s)" % (pid, os.path.basename(command.split()[0]))
    return ""


def end(s, b, why):
    for group in (s["running"], s["queue"]):
        if b in group:
            group.remove(b)
    s["recent"] = (s["recent"] + [dict(b, ended=now(), why=why)])[-50:]
    log("END %s [%s] %s: %s" % (b["id"], b["project"], b["purpose"], why))


def post(msgs, sender, to, kind, text, **more):
    msgs.append(dict(more, id=more.get("id") or new_id(), to=to, kind=kind, text=text, at=now(), read=[]))
    msgs[-1]["from"] = sender
    log("%s %s %s -> %s" % (kind.upper(), msgs[-1]["id"], sender, to))


def apply_owned(owned, m):
    import cleanup as c
    if m["op"] == "own":
        try:
            c.overlap(m["path"], owned)
        except c.Refused:
            return
        owned["live"].append(dict({k: m[k] for k in ("id", "project", "path", "rebuild", "identity")}, at=now()))
        log("OWN %s [%s] %s (back with: %s)" % (m["id"], m["project"], m["path"], m["rebuild"]))
        return
    for o in [o for o in owned["live"] if o["id"] == m["id"] and o["project"] == m["project"]]:
        owned["live"].remove(o)
        if m["op"] == "cleaned":
            owned["gone"] = (owned["gone"] + [dict(o, size=m["size"], deleted=now())])[-500:]
            log("DELETED %s [%s] %s, %d MB (back with: %s)" % (o["id"], o["project"], o["path"], m["size"] >> 20, o["rebuild"]))
        else:
            log("DISOWN %s [%s] %s" % (o["id"], o["project"], o["path"]))


def apply(s, msgs, m, mac):
    p, op, t = s["policy"], m["op"], now()
    kind, b, _ = find(s, m.get("id"))
    pids = lambda ids: {str(i): mac["procs"][i][2] for i in ids if i in mac["procs"]}  # noqa: E731
    decides = m.get("project") in p["deciders"].split(",")
    if op == "request" and kind is None:
        minutes = min(int(m["minutes"]) or p["default_minutes"], p["max_minutes"])
        b = {k: m[k] for k in ("id", "project", "session", "purpose", "gpu", "quiet")}
        b.update(cpu=int(m["cpu"]), mem=int(m["mem"]), minutes=minutes, asked=t, seen=t,
                 waits=bool(m.get("pid")), pids=pids([m.get("pid")]))
        s["queue"].append(b)
        log("ASK %s [%s] %s (%s) %d min" % (b["id"], b["project"], b["purpose"], size(b), minutes))
    elif op == "heartbeat" and b:
        b["seen"] = t
    elif op == "pids" and kind == "running":
        b["pids"] = pids(m["pids"])
        b["seen"] = t
    elif op == "release" and kind in ("queued", "running"):
        end(s, b, m.get("why") or "released")
    elif op == "extend" and kind == "running":
        if s["queue"]:
            b["note"] = "extend refused: %d waiting" % len(s["queue"])
        else:
            b["until"] = max(b["until"], t + min(int(m["minutes"]), p["max_minutes"]) * 60)
            b.pop("note", None)
    elif op in ("tell", "ask"):
        more = {"open": True} if op == "ask" else {}
        post(msgs, m["project"], m["to"], op, m["text"], id=m["id"], **more)
    elif op == "answer":
        for q in msgs:
            if q["id"] == m["re"]:
                q["open"] = False
                post(msgs, m["project"], q["from"], "answer", m["text"], id=m["id"], re=q["id"])
                break
    elif op == "read":
        for q in msgs:
            if q["id"] in m["ids"] and m["project"] not in q["read"]:
                q["read"].append(m["project"])
    elif op == "hold" and decides:
        s["hold"] = {"until": t + int(m["minutes"]) * 60, "by": m["project"], "reason": m.get("reason") or "no reason given"}
        log("HOLD %s min by %s" % (m["minutes"], m["project"]))
    elif op == "resume" and decides:
        s["hold"] = None
        log("RESUME by " + m["project"])
    elif op == "policy" and decides:
        p[m["key"]] = m["value"]
        log("POLICY %s=%s by %s" % (m["key"], m["value"], m["project"]))
    elif op in ("first", "force") and kind == "queued" and decides:
        s["queue"].remove(b)
        s["queue"].insert(0, b)
        b["first"] = True
        b["force"] = op == "force"
        log("%s %s by %s" % (op.upper(), b["id"], m["project"]))


def blocked(s, b, mac):
    """Why booking b can't start now, or ''."""
    p, busy = s["policy"], s["running"]
    if b.get("force"):
        return ""
    if s.get("hold") and b["project"] != "kaleb":
        return "held by %s until %s: %s" % (s["hold"]["by"], clock(s["hold"]["until"]), s["hold"]["reason"])
    for r in busy:
        if r["quiet"] or b["quiet"]:
            return "%s needs a quiet Mac; %s [%s] is running" % ("it" if b["quiet"] else r["id"], r["id"], r["project"])
        if r["gpu"] and b["gpu"]:
            return "the GPU is booked by %s [%s]" % (r["id"], r["project"])
    cores = p["cores"] or mac["cores"]
    if busy and sum(r["cpu"] for r in busy) + b["cpu"] > cores:
        return "cores: %d of %d booked" % (sum(r["cpu"] for r in busy), cores)
    if busy and sum(r["mem"] for r in busy) + b["mem"] > p["mem_mb"]:
        return "memory: %d of %d MB booked" % (sum(r["mem"] for r in busy), p["mem_mb"])
    if mac["free_mb"] is not None and mac["free_mb"] < min(b["mem"], p["min_free_mb"]):
        return "memory is low: %d MB can be reclaimed" % mac["free_mb"]
    heavy = b["gpu"] or b["quiet"] or b["cpu"] > p["heavy_cores"] or b["mem"] > p["heavy_mem_mb"]
    if heavy and mac["disk_gb"] < p["min_disk_gb"]:
        return "disk is low: %d GB free, floor %d for heavy jobs" % (mac["disk_gb"], p["min_disk_gb"])
    if heavy and b["project"] != "kaleb":
        if p["discord_hold"] and mac["discord"]:
            return "Discord is open: no heavy jobs"
        other = unbooked(s, mac)
        if other:
            return "a model run with no booking is busy: " + other
    return ""


def one_pass():
    t, mac = now(), machine()
    s = load(STATE, {})
    for key, value in (("queue", []), ("running", []), ("recent", []), ("policy", {}), ("hold", None)):
        s.setdefault(key, value)
    s["policy"] = dict(DEFAULT_POLICY, **s["policy"])
    p, msgs, owned = s["policy"], load(MSGS, []), owned_files()
    done = []
    for name in sorted(n for n in os.listdir(INBOX) if not n.startswith(".")):
        path = os.path.join(INBOX, name)
        try:
            with open(path) as f:
                m = json.load(f)
            if m["op"] in ("own", "disown", "cleaned"):
                apply_owned(owned, m)
            else:
                apply(s, msgs, m, mac)
        except (ValueError, KeyError, TypeError, AttributeError) as e:
            log("BAD %s: %r" % (name, e))
        done.append(path)
    if s["hold"] and t >= s["hold"]["until"]:
        s["hold"] = None
    for b in list(s["running"]):
        if b["pids"] and mac["procs"]:  # bound to a process: it holds what it uses until it is gone, however late
            if not alive(b, mac["procs"]):
                end(s, b, "its process is gone")
            elif t > b["until"]:
                b["note"] = "over its time"
                if s["queue"] and not b.get("told"):
                    b["told"] = True
                    post(msgs, "macshare", b["project"], "tell", "Booking %s (%s) is over its time and %s [%s] waits. "
                         "Please finish or stop it when you can." % (b["id"], b["purpose"], s["queue"][0]["id"],
                                                                     s["queue"][0]["project"]))
        elif not b["pids"] and t > b["until"]:
            end(s, b, "its %d minutes are over" % b["minutes"])
    for b in list(s["queue"]):
        if b["waits"] and mac["procs"] and not alive(b, mac["procs"]):
            end(s, b, "its process is gone")
        elif not b["waits"] and t - b["seen"] > p["queue_ttl_min"] * 60:
            end(s, b, "nobody asked about it for %d minutes" % p["queue_ttl_min"])
    # Queue order; a later booking that fits may pass, until the first in line has waited too long or was put first.
    front = None
    for b in list(s["queue"]):
        why = blocked(s, b, mac)
        if front and not why and not b.get("force"):
            if front.get("first") or t - front["asked"] > p["pass_limit_min"] * 60:
                why = "%s [%s] is first in line" % (front["id"], front["project"])
        if why:
            b["note"] = why
            front = front or b
            continue
        s["queue"].remove(b)
        b.pop("note", None)
        b.update(started=t, until=t + b["minutes"] * 60, seen=t)
        s["running"].append(b)
        log("START %s [%s] %s (load %.1f)" % (b["id"], b["project"], b["purpose"], mac["load"]))
    s["tick"] = t
    s["machine"] = "load %.1f, %s MB reclaimable, %d GB disk free%s" % (
        mac["load"], "?" if mac["free_mb"] is None else mac["free_mb"], mac["disk_gb"],
        ", Discord open" if mac["discord"] else "")
    save(STATE, s)
    save(MSGS, [m for m in msgs if m.get("open") or t - m["at"] < KEEP_MESSAGES_S])
    save(OWNED, owned)
    for path in done:  # only now: a pass that dies before saving leaves its messages for the next one
        os.remove(path)
    if os.path.exists(LOG) and os.path.getsize(LOG) > 1 << 20:
        os.replace(LOG, LOG + ".old")


def tick(_a=None):
    import fcntl
    os.makedirs(INBOX, exist_ok=True)
    with open(os.path.join(D, ".lock"), "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        one_pass()


def main(argv):
    cmd = []
    if "--" in argv:
        i = argv.index("--")
        argv, cmd = argv[:i], argv[i + 1:]
    ap = argparse.ArgumentParser(prog="macshare", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="op", required=True)

    def command(name, fn, *positional, project=False):
        sp = sub.add_parser(name)
        for arg in positional:
            sp.add_argument(arg, type=int if arg == "minutes" else str)
        if project:
            sp.add_argument("--project", required=True)
        sp.set_defaults(fn=fn)
        return sp

    for name, fn in (("run", cmd_run), ("request", cmd_request)):
        sp = command(name, fn)
        sp.add_argument("--project", default="")
        sp.add_argument("--session", default="", help="thread or lane name")
        sp.add_argument("--purpose", default="")
        sp.add_argument("--cpu", type=int, default=4, help="cores it keeps busy (default 4)")
        sp.add_argument("--mem", type=int, default=2048, help="MB it needs at its peak (default 2048)")
        sp.add_argument("--gpu", action="store_true", help="uses the GPU; one such job at a time")
        sp.add_argument("--quiet", action="store_true", help="timings: nothing else may run beside it")
        sp.add_argument("--minutes", type=int, default=0)
        if name == "run":
            sp.add_argument("--booking", default="", help="use this booking from `request`, and keep it")
            sp.add_argument("--timeout", type=int, default=0, help="give up after this many minutes in the queue")
    command("status", cmd_status, "id")
    command("release", cmd_booking, "id")
    command("extend", cmd_booking, "id", "minutes")
    command("board", cmd_board)
    command("tell", cmd_message, "to", "text", project=True)
    command("ask", cmd_message, "to", "text", project=True)
    command("answer", cmd_message, "id", "text", project=True)
    sp = command("inbox", cmd_inbox, project=True)
    sp.add_argument("--peek", action="store_true")
    sp.add_argument("--all", action="store_true")
    sp.add_argument("--wait", type=int, metavar="MINUTES")
    command("first", cmd_decide, "id", project=True)
    command("force", cmd_decide, "id", project=True)
    command("hold", cmd_decide, "minutes", project=True).add_argument("reason", nargs="?", default="")
    command("resume", cmd_decide, project=True)
    command("policy", cmd_decide, "kv", project=True)
    sp = command("clean", cmd_clean, project=True)
    what = sp.add_mutually_exclusive_group()
    what.add_argument("--own", default="", metavar="PATH")
    what.add_argument("--delete", nargs="+", default=[], metavar="ID")
    what.add_argument("--forget", default="", metavar="ID")
    sp.add_argument("--rebuild", default="", metavar="TEXT")
    command("tick", tick)
    a = ap.parse_args(argv)
    a.cmd = cmd
    a.fn(a)


if __name__ == "__main__":
    main(sys.argv[1:])
