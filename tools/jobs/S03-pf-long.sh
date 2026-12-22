#!/bin/bash
# PR #2674: the programs that looked slower on the M2 on 2026-12-22, 40 interleaved pairs each. From an ail checkout root:
#   S03-pf-long.sh
# Pass mark, set before the run: no program's median paired difference above +1.0%.
set -euo pipefail
BASE=e2f012db; PF=697895e95f11558c527d26a8d5682e3eb19db7ce
W=$(mktemp -d "${TMPDIR:-/tmp}/s03long.XXXXXX"); mkdir "$W/tmp"; export TMPDIR="$W/tmp"
trap 'for t in base pf; do git worktree remove --force "$W/$t" 2>/dev/null || true; done; rm -rf "$W"' EXIT
git fetch -q origin main claude/gc-mark-prefetch
git worktree add -q --detach "$W/base" "$BASE"; git worktree add -q --detach "$W/pf" "$PF"
echo "host $(uname -srm) base $BASE pf $PF"
P=tools/perfbench
for t in base pf; do
  (cd "$W/$t"; ./ail help >/dev/null; for f in latency/reqlat alloc/gc_tree alloc/gc_heap alloc/objs_par; do ./ail build "$P/$f.ail" -o "$W/$(basename "$f")_$t" --no-cache; done) || { echo "build failed: $t"; exit 1; }
done
python3 - "$W" "$W/pf/$P" <<'PY'
import os,re,statistics as S,subprocess,sys,time
W,P=sys.argv[1:3]; bad=[]
A={"reqlat":["2000000","200000"],"gc_tree":["10"]}
for T in ("1",""):
    env=dict(os.environ); env.pop("AIL_THREADS",None)
    if T: env["AIL_THREADS"]=T
    for n in ("alloc/gc_tree","alloc/gc_heap","alloc/objs_par","latency/reqlat"):
        b=os.path.basename(n); f="%s/%s.args"%(P,n); a=A.get(b) or (open(f).read().split() if os.path.exists(f) else [])
        r={"base":[],"pf":[]}; ps={"base":[],"pf":[]}
        for k in range(40):
            for v in (("base","pf") if k%2 else ("pf","base")):
                t=time.time(); q=subprocess.run(["%s/%s_%s"%(W,b,v)]+a,env=env,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,text=True,check=True)
                r[v].append(time.time()-t); m=re.search(r"max_pause_us (\d+)",q.stderr); ps[v].append(int(m.group(1))/1000 if m else 0)
        B,F=r["base"],r["pf"]; d=S.median(y/x-1 for x,y in zip(B,F))
        if d>0.01: bad.append("%s T=%s"%(b,T or "default"))
        print("%-9s threads=%-7s min %.3f -> %.3f  median %.3f -> %.3f  paired %+.1f%%  pause_ms %.1f -> %.1f"%(b,T or "default",min(B),min(F),S.median(B),S.median(F),100*d,S.median(ps["base"]),S.median(ps["pf"])),flush=True)
print("PASS" if not bad else "SLOWER: "+", ".join(bad))
PY
echo "S03-LONG DONE"
