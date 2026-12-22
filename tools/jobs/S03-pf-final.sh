#!/bin/bash
# PR #2674 on its merged head, against the main it was merged with. Run from an ail checkout root.
#   S03-pf-final.sh time    builds both trees, times them interleaved (medians of 7), compares outputs, runs the GC verifier
#   S03-pf-final.sh gate    ready-check and the changed-suites gate on the pf tree (Linux; about as long as a --changed gate)
# With seed 2026.12.13a both trees build from the seed: no copied compiler, no edited prim.ail.
set -euo pipefail
MODE=${1:?time or gate}
BASE=${BASE:-e2f012db}; PF=${PF:-697895e95f11558c527d26a8d5682e3eb19db7ce}
W=$(mktemp -d "${TMPDIR:-/tmp}/s03pf.XXXXXX"); mkdir "$W/tmp"; export TMPDIR="$W/tmp"
trap 'for t in base pf; do git worktree remove --force "$W/$t" 2>/dev/null || true; done; [ "$MODE" = gate ] || rm -rf "$W"' EXIT
git fetch -q origin main claude/gc-mark-prefetch
mk() { git worktree add -q --detach "$W/$1" "$2"; echo "$1 $(git -C "$W/$1" rev-parse HEAD)"; }
echo "host $(uname -srm)"
mk pf "$PF"
if [ "$MODE" = gate ]; then
  cd "$W/pf"; rc=0
  tools/gate/ready-check.sh "$BASE" || rc=1
  tools/gate/mac-gate.sh --changed "$BASE" || rc=1
  echo "gate logs: $TMPDIR/ail-gate"; cd - >/dev/null; exit $rc
fi
mk base "$BASE"
P=tools/perfbench
PROGS="latency/reqlat alloc/gc_tree alloc/gc_heap alloc/bt_par alloc/objs_par text/gcchurn text/gcints text/jsonparse programs/binarytrees programs/wordfreq"
for t in base pf; do
  (cd "$W/$t" && ./ail help >/dev/null) && [ -x "$W/$t/.native/ail" ] || { echo "CLI build failed: $t"; exit 1; }
  for f in $PROGS; do
    (cd "$W/$t" && ./ail build "$P/$f.ail" -o "$W/$(basename "$f")_$t" --no-cache) || { echo "build failed: $t $f"; exit 1; }
  done
done
python3 - "$W" "$W/pf/$P" $PROGS <<'PY'
import os,re,statistics,subprocess,sys,time
W,P=sys.argv[1:3]; progs=sys.argv[3:]
special={"reqlat":["2000000","200000"],"gc_tree":["10"]}
def run(name,v,env):
    b=os.path.basename(name); a=special.get(b)
    f="%s/%s.args"%(P,name)
    if a is None: a=open(f).read().split() if os.path.exists(f) else []
    i="%s/%s.in"%(P,name); i=i if os.path.exists(i) else os.devnull
    out="%s/out.%s"%(W,v); err="%s/err.%s"%(W,v)
    with open(i,"rb") as si,open(out,"wb") as so,open(err,"wb") as se:
        t=time.time(); p=subprocess.Popen(["%s/%s_%s"%(W,b,v)]+a,env=env,stdin=si,stdout=so,stderr=se)
        _,st,ru=os.wait4(p.pid,0); w=time.time()-t
    e=open(err,errors="replace").read(); m=re.search(r"max_pause_us (\d+)",e)
    return st,w,ru.ru_utime+ru.ru_stime,int(m.group(1))/1000 if m else 0,open(out,"rb").read(),e
def calm():
    while os.getloadavg()[0]>=3: print("load >= 3, waiting",flush=True); time.sleep(30)
bad=0
for T in ("1",""):
    env=dict(os.environ); env.pop("AIL_THREADS",None)
    if T: env["AIL_THREADS"]=T
    for name in progs:
        calm(); res={"base":[],"pf":[]}; outs={}
        for r in range(7):
            for v in ("base","pf") if r%2==0 else ("pf","base"):
                st,w,c,ps,o,e=run(name,v,env)
                if st: bad+=1; print("FAILED",name,v,"status",st,e[-300:])
                res[v].append((w,c,ps)); outs[v]=o
        md={v:[statistics.median(x[i] for x in res[v]) for i in range(3)] for v in res}
        b,p=md["base"],md["pf"]
        # reqlat and bt_par style programs may print times: a difference is reported, not fatal.
        print("%-12s threads=%-7s wall %.3f -> %.3f (%+.1f%%)  cpu %.3f -> %.3f  pause_ms %.1f -> %.1f  output %s"%(os.path.basename(name),T or "default",b[0],p[0],(p[0]/b[0]-1)*100,b[1],p[1],b[2],p[2],"same" if outs["base"]==outs["pf"] else "DIFFERS"),flush=True)
for T in ("1","4"):
    env=dict(os.environ,AIL_THREADS=T,AIL_GC_VERIFY="1")
    for name in progs[:5]:
        st,_,_,_,_,e=run(name,"pf",env); ok=st==0
        bad+=not ok; print("verify %-10s threads=%s %s"%(os.path.basename(name),T,"ok" if ok else "FAILED "+e[-300:]),flush=True)
print("S03-PF DONE, failures: %d"%bad); sys.exit(1 if bad else 0)
PY
