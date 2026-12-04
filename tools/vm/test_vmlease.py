#!/usr/bin/env python3
"""Tests for vmlease against a fake TrueNAS (VMLEASE_FAKE=1) and a fixed clock (VMLEASE_NOW).
Run: python3 tools/vm/test_vmlease.py   (prints PASS or the first failure)"""
import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
D = tempfile.mkdtemp(prefix="vmlease-test-")
T = [1_800_000_000]


def env():
    return dict(os.environ, VMLEASE_DIR=D, VMLEASE_FAKE="1", VMLEASE_NOW=str(T[0]))


def cli(*a):
    r = subprocess.run([sys.executable, os.path.join(HERE, "vmlease.py")] + list(a), env=env(),
                       capture_output=True, text=True, timeout=30)
    assert r.returncode == 0, (a, r.stderr)
    return r.stdout.strip()


def send(op, **f):  # what the client commands write, without their wait for the broker
    sys.path.insert(0, HERE)
    os.environ["VMLEASE_DIR"] = D
    import importlib
    import vmlease
    importlib.reload(vmlease)
    vmlease.send(op, **f)


def tick(advance=15):
    T[0] += advance
    cli("tick")


def state():
    with open(os.path.join(D, "state.json")) as f:
        return json.load(f)


def fake(**vms):
    p = os.path.join(D, "fake.json")
    fk = json.load(open(p)) if os.path.exists(p) else {"linux": {"state": "STOPPED"}, "win": {"state": "STOPPED"}}
    for vm, v in vms.items():
        fk[vm].update(v)
    fk["_calls"] = []
    json.dump(fk, open(p, "w"))


def calls():
    return json.load(open(os.path.join(D, "fake.json"))).get("_calls", [])


def lease(vm):
    return state()["vms"][vm]["lease"]


def ask(lid, vm, project="ail-llm", minutes=60):
    send("request", id=lid, vm=vm, project=project, session="lane", purpose="test " + lid, minutes=minutes)


def check(cond, what):
    if not cond:
        print("FAIL: " + what)
        print(cli("list"))
        print(open(os.path.join(D, "log.txt")).read())
        sys.exit(1)


# 1. linux already on and idle with no lease: a request is granted and ready in one tick, with no power calls
fake(linux={"state": "RUNNING", "busy": False}, win={"state": "STOPPED", "busy": False})
ask("a1", "linux")
tick()
check(lease("linux") and lease("linux")["status"] == "ready", "a1 ready on running linux")
check(calls() == [], "no power calls for a running VM")

# 2. win asked while linux is leased (one VM at a time): queued, nothing stopped
ask("b1", "win", project="ail")
tick()
check([q["id"] for q in state()["queue"]] == ["b1"], "b1 queued")
check(calls() == [], "leased linux not stopped")
check("queued for win, position 1" in cli("status", "b1"), "status shows queue position")

# 3. extend is refused while someone waits
send("extend", id="a1", minutes=60)
tick()
check("extend refused" in lease("linux").get("note", "") or "EXTEND refused" in open(os.path.join(D, "log.txt")).read(),
      "extend refused while b1 waits")

# 4. release linux: win is granted, linux stopped, win started and ready
send("release", id="a1")
tick()
check(lease("linux") is None, "a1 released")
check(calls() == ["stop linux", "start win"], "switch calls: %s" % calls())
check(lease("win")["status"] == "ready", "b1 ready on win")
check(state()["recent"][-1]["ended_why"] == "released", "a1 in recent")

# 5. a lease ends at its expiry
fake()
ask("c1", "linux", minutes=5)
tick()
check(state()["queue"][0]["id"] == "c1", "c1 waits for win")
T[0] += 60 * 60
tick()
check(lease("win") is None and "expired" in state()["recent"][-1]["ended_why"], "b1 expired after 60 min")
check(lease("linux")["status"] == "ready", "c1 granted after b1 expired")

# 6. a lease that sent a heartbeat and then went quiet for 20 minutes is reclaimed
send("heartbeat", id="c1")
tick()
T[0] += 21 * 60 - 15
send("extend", id="c1", minutes=240)  # nobody waits: allowed, so only the heartbeat rule can end it
tick()
check(lease("linux") is None and "no heartbeat" in state()["recent"][-1]["ended_why"], "c1 reclaimed on heartbeat")

# 7. a VM that is busy with no lease is never stopped; idle_check=false overrides
fake(linux={"state": "RUNNING", "busy": True}, win={"state": "STOPPED"})
ask("d1", "win", project="ail")
tick()
check(lease("win")["status"] == "starting" and "busy" in lease("win").get("note", ""), "d1 waits for busy linux")
check(calls() == [], "busy linux not stopped")
send("policy", key="idle_check", value="false")
tick()
check(calls() == ["stop linux", "start win"], "idle_check=false stops linux: %s" % calls())
check(lease("win")["status"] == "ready", "d1 ready")
send("policy", key="idle_check", value="true")
send("release", id="d1")
tick()

# 8. paused: asks wait for Kaleb's approve; approve jumps the queue
send("pause")
ask("e1", "linux")
ask("e2", "linux", project="ail")
tick()
check(len(state()["queue"]) == 2 and lease("linux") is None, "paused: nothing granted")
check("waiting for Kaleb" in cli("status", "e1"), "status says paused")
send("approve", id="e2")
tick()
check(lease("linux") and lease("linux")["id"] == "e2", "approved e2 granted first")
send("resume")
send("revoke", vm="linux")
tick()
check(state()["recent"][-1]["ended_why"] == "revoked by Kaleb", "revoke")
check(lease("linux")["id"] == "e1", "e1 granted after resume")
send("release", id="e1")

# 9. queued asks nobody refreshes are dropped after queue_ttl_min; a heartbeat keeps one alive
fake(linux={"state": "RUNNING", "busy": False}, win={"state": "STOPPED"})
ask("f1", "linux")
ask("g1", "win")
ask("g2", "win")
tick()
T[0] += 100 * 60
send("heartbeat", id="g2")
T[0] += 30 * 60
tick()
q = [x["id"] for x in state()["queue"]]
check("g1" not in q and lease("win")["id"] == "g2", "g1 dropped, g2 kept and granted once f1 expired: %s" % q)

# 10. a refused start (TrueNAS: cannot guarantee memory) shows on the lease and is retried
send("release", id="g2")
fk = json.load(open(os.path.join(D, "fake.json")))
fk["_refuse_start"] = True
json.dump(fk, open(os.path.join(D, "fake.json"), "w"))
ask("h1", "linux")
tick()
check(lease("linux")["status"] == "starting" and "start failed" in lease("linux").get("note", ""), "start failure noted")
fk = json.load(open(os.path.join(D, "fake.json")))
fk["_refuse_start"] = False
json.dump(fk, open(os.path.join(D, "fake.json"), "w"))
tick()
check(lease("linux")["status"] == "ready", "start retried")

# 11. a junk inbox file is discarded; list renders
open(os.path.join(D, "inbox", "0-junk-request.json"), "w").write("{not json")
T[0] += 120
tick()
check(not os.listdir(os.path.join(D, "inbox")), "inbox drained")
check("win" in cli("list"), "list")
print("PASS (11 scenarios)")
