#!/bin/bash
# Lists the functions that the bytepush fault of seed 2026.12.30a builds differently. Runs on Linux x86-64 and checks each
# program as it is built for Linux x86-64, macOS (ARM64) and Windows (x86-64).
#
#   bash bytepush-check.sh AIL_CHECKOUT PROGRAM.ail [MORE.ail ...]
#   TARGETS="aarch64-macos" bash bytepush-check.sh ...      only these targets
#
# AIL_CHECKOUT is a git checkout of kksimp/ail that has commit f94c1f8c or 6fca6b53, on a branch or only fetched. It is
# only read: the script works in a checkout of its own in a new temporary folder, adds a patch to one compiler file there (below, plain text) and builds that
# compiler once, which takes some minutes. Then it lowers each program with the repaired pass and the faulty one and
# compares every function. Nothing of the programs is run or written.
set -euo pipefail
[ $# -ge 2 ] || { sed -n 2,13p "$0"; exit 2; }
ail=$(cd "$1" && pwd); shift
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
targets=${TARGETS:-x86_64-linux aarch64-macos x86_64-windows}
at=
for c in 6fca6b53 f94c1f8c; do
    [ -n "$at" ] || at=$(git -C "$ail" rev-parse -q --verify "$c^{commit}" 2>/dev/null) || at=
done
[ -n "$at" ] || { echo "$ail has neither commit f94c1f8c nor 6fca6b53: git fetch origin main first"; exit 2; }
# A repository that reads the objects of the checkout, so that a commit on no branch is found too (a clone leaves it out).
objects=$(cd "$ail" && cd "$(git rev-parse --git-path objects)" && pwd)
git init -q "$work/ail"
echo "$objects" > "$work/ail/.git/objects/info/alternates"
git -C "$work/ail" checkout -q --detach "$at"
sed -n '/^PATCH_BEGIN$/,/^PATCH_END$/p' "$0" | sed '1d;$d' > "$work/check.patch"
git -C "$work/ail" apply "$work/check.patch"
unset AIL_ROOT AIL_COMPILER AIL_NATIVE_FRESH AIL_OPT_OFF
echo "building the checking compiler ($at) ..."
printf 'fn main()\n    print(1)\n' > "$work/one.ail"
"$work/ail/ail" build --counts "$work/one.ail" > "$work/log" 2>&1 || { tail -20 "$work/log"; exit 2; }
# It has to find the fault in a program that has it.
cat > "$work/known.ail" <<'EOF'
struct Table
    names Map[int, int]
    n int

fn known(mut out List[u8], t Table, v int) int
    out.push_i64_le(v)
    at := out.len()
    names := t.names
    out.push_i64_le(at)
    out.push_i64_le(v)
    names.len()

fn main()
    mut out := List[u8]()
    print(known(mut out, Table(names: {1: 2}, n: 2), 5))
EOF
for t in $targets; do
    "$work/ail/ail" build --counts --target "$t" "$work/known.ail" > "$work/log" 2>&1 || true
    grep -q '^BYTEPUSH built differently: known$' "$work/log" || { echo "the check does not work for $t:"; tail -20 "$work/log"; exit 2; }
done
bad=0
for f in "$@"; do
    for t in $targets; do
        if ! "$work/ail/ail" build --counts --target "$t" "$f" > "$work/log" 2>&1; then
            echo "$f ($t): does not build, NOT checked:"; tail -5 "$work/log"; bad=2; continue
        fi
        if grep '^BYTEPUSH' "$work/log" | sort -u; then
            echo "$f ($t): the functions above are affected"; [ $bad = 2 ] || bad=1
        else
            echo "$f ($t): no function is affected"
        fi
    done
done
exit $bad
PATCH_BEGIN
diff --git a/compiler/mir/bytepush.ail b/compiler/mir/bytepush.ail
index 15091c88c..66c81c82c 100644
--- a/compiler/mir/bytepush.ail
+++ b/compiler/mir/bytepush.ail
@@ -28,7 +28,17 @@ struct BytePush
     m int
     cap int
 
+## Checking compiler only: names each function that the pass of seed 2026.12.30a builds differently.
 fn byte_pushes(f Func) Func
+    g := byte_pushes_new(f)
+    o := byte_pushes_old(f)
+    if o.name == "!trap"
+        io.eprint("BYTEPUSH build stops: {f.name}")
+    elif not bp_same(o, g)
+        io.eprint("BYTEPUSH built differently: {f.name}")
+    g
+
+fn byte_pushes_new(f Func) Func
     mut g := f
     if bp_find(g, defs_of(g)).len() == 0
         return f
@@ -146,11 +156,11 @@ fn bp_value(mut g Func, t Ty) int
     g.names.push("")
     g.vals.len() - 1
 
-fn bp_prim(mut g Func, b int, name str, args List[int]) int
+fn bp_prim(mut g Func, mut to List[Inst], name str, args List[int]) int
     v := bp_value(mut g, Ty.Int)
     mut i := inst(v, "prim", args)
     i.name = name
-    g.blocks[b].insts.push(i)
+    to.push(i)
     v
 
 ## The list whose length `i` reads, or -1.
@@ -348,6 +358,8 @@ fn bp_carry(mut g Func, x int)
             starts[b] = bp_value(mut g, Ty.Int)
     mut repl := [v for v in 0..g.vals.len() + 2 * nb]
     mut done := [false for _ in 0..nb]
+    # The new instructions go in when all blocks are done: until then `defs` finds an address in the block it is in.
+    mut fresh := [block.insts for block in g.blocks]
     mut moved := true
     while moved
         moved = false
@@ -372,11 +384,13 @@ fn bp_carry(mut g Func, x int)
                     elif bp_sets(g, defs, x, i)
                         now = i.arg(1)
                 kept.push(i)
-            g.blocks[b].insts = kept
             if ahead[b] and now < 0
-                p := bp_prim(mut g, b, "list_addr", [x])
-                now = bp_prim(mut g, b, "load64", [p])
+                p := bp_prim(mut g, mut kept, "list_addr", [x])
+                now = bp_prim(mut g, mut kept, "load64", [p])
+            fresh[b] = kept
             ends[b] = now
+    for b in 0..nb
+        g.blocks[b].insts = fresh[b]
     for b in 0..nb
         for e in 0..g.blocks[b].term.targets.len()
             t := g.blocks[b].term.targets[e]
@@ -433,6 +447,8 @@ fn bp_once(mut g Func, x int)
 fn bp_tidy(mut g Func)
     defs := defs_of(g)
     mut repl := [v for v in 0..g.vals.len()]
+    # As in `bp_carry`: `defs` holds only while every block still has its instructions.
+    mut gone := [Set[int]() for _ in g.blocks]
     for b in 0..g.blocks.len()
         mut held := Map[int, int]()
         mut data := Map[int, int]()
@@ -457,10 +473,12 @@ fn bp_tidy(mut g Func)
                 held.clear()
             if data.len() > 0 and data.keys().any(|x| bp_forgets(g, defs, x, i))
                 data.clear()
-        if dead.len() > 0
+        gone[b] = dead
+    for b in 0..g.blocks.len()
+        if gone[b].len() > 0
             g.blocks[b].insts = [
                 g.blocks[b].insts[k]
-                for k in 0..g.blocks[b].insts.len() if not dead.contains(k)
+                for k in 0..g.blocks[b].insts.len() if not gone[b].contains(k)
             ]
     rename(mut g, repl)
 
@@ -479,3 +497,195 @@ fn bp_silent(g Func, defs List[Def], i Inst) bool
                 or i.name.starts_with("store")
                 or i.name.starts_with("pstore")
         _ => i.is_pure()
+
+## Whether two functions are the same; a constant that is not a number equals itself here.
+fn bp_same(o Func, g Func) bool
+    if o.vals != g.vals or o.blocks.len() != g.blocks.len()
+        return false
+    for b in 0..o.blocks.len()
+        x := o.blocks[b]
+        y := g.blocks[b]
+        if x.params != y.params or x.term != y.term or x.insts.len() != y.insts.len()
+            return false
+        for k in 0..x.insts.len()
+            mut i := x.insts[k]
+            mut j := y.insts[k]
+            if i.fimm.is_nan() and j.fimm.is_nan()
+                i.fimm = 0.0
+                j.fimm = 0.0
+            if i != j
+                return false
+    true
+
+fn byte_pushes_old(f Func) Func
+    mut g := f
+    if bp_find(g, defs_of(g)).len() == 0
+        return f
+    drop_unreachable(mut g)
+    if bp_copies(mut g)
+        simplify_in(mut g)
+    bp_reserve(mut g)
+    for x in bp_lists(bp_find(g, defs_of(g)))
+        bp_carry_old(mut g, x)
+        if g.name == "!trap"
+            return g
+    simplify_in(mut g)
+    for x in bp_lists(bp_find(g, defs_of(g)))
+        bp_once(mut g, x)
+    simplify_in(mut g)
+    merge_blocks_in(mut g)
+    bp_tidy_old(mut g)
+    g
+
+
+fn bp_carry_old(mut g Func, x int)
+    defs := defs_of(g)
+    pushes := bp_find(g, defs).filter(|p| p.list == x)
+    nb := g.blocks.len()
+    # The cold path of a push leaves the length as it is.
+    mut slow := [false for _ in 0..nb]
+    for p in pushes
+        slow[p.slow] = true
+    # At its end a block knows the length (1), does not (2), or knows it if it did at its start (0).
+    mut after := [0 for _ in 0..nb]
+    mut wants := [false for _ in 0..nb]
+    mut forgets := [false for _ in 0..nb]
+    for b in 0..nb
+        if slow[b]
+            continue
+        for i in g.blocks[b].insts
+            if bp_forgets(g, defs, x, i)
+                after[b] = 2
+                forgets[b] = true
+            elif bp_len_of(g, defs, i) == x
+                if after[b] == 0
+                    wants[b] = true
+                after[b] = 1
+            elif bp_sets(g, defs, x, i)
+                after[b] = 1
+    # A loop that pushes and never forgets loads the length once, in front.
+    mut ahead := [false for _ in 0..nb]
+    for lp in find_loops(g)
+        if lp.pre < 0 or lp.member[defs[x].block] or lp.blocks.any(|b| forgets[b])
+            continue
+        if pushes.any(|p| lp.member[p.block])
+            ahead[lp.pre] = true
+    mut preds := [List[int]() for _ in 0..nb]
+    for b in 0..nb
+        for t in g.blocks[b].term.targets
+            preds[t].push(b)
+    # The blocks that read it, or lead to one that does: no other block carries it.
+    mut more := true
+    while more
+        more = false
+        for b in 0..nb
+            if not wants[b] and after[b] == 0 and g.blocks[b].term.targets.any(|t| wants[t])
+                wants[b] = true
+                more = true
+    # The blocks that know it at their start: those all of whose predecessors know it at their end.
+    mut knows := [b != 0 and wants[b] and preds[b].len() > 0 for b in 0..nb]
+    more = true
+    while more
+        more = false
+        for b in 0..nb
+            if knows[b]
+                and preds[b].any(|p| not (ahead[p] or after[p] == 1 or after[p] == 0 and knows[p]))
+                knows[b] = false
+                more = true
+    # A block with more than one way in gets the length as a parameter.
+    mut ends := [-1 for _ in 0..nb]
+    mut starts := [-1 for _ in 0..nb]
+    for b in 0..nb
+        if knows[b] and preds[b].len() > 1
+            starts[b] = bp_value(mut g, Ty.Int)
+    mut repl := [v for v in 0..g.vals.len() + 2 * nb]
+    mut done := [false for _ in 0..nb]
+    mut moved := true
+    while moved
+        moved = false
+        for b in 0..nb
+            if done[b] or knows[b] and preds[b].len() == 1 and not done[preds[b][0]]
+                continue
+            if knows[b] and preds[b].len() == 1
+                starts[b] = ends[preds[b][0]]
+            done[b] = true
+            moved = true
+            mut now := starts[b]
+            mut kept := List[Inst]()
+            for i in g.blocks[b].insts
+                if not slow[b]
+                    if bp_forgets(g, defs, x, i)
+                        now = -1
+                    elif bp_len_of(g, defs, i) == x
+                        if now >= 0
+                            repl[i.dst] = now
+                            continue
+                        now = i.dst
+                    elif bp_sets(g, defs, x, i)
+                        now = i.arg(1)
+                kept.push(i)
+            g.blocks[b].insts = kept
+            if ahead[b] and now < 0
+                p := bp_prim_old(mut g, b, "list_addr", [x])
+                now = bp_prim_old(mut g, b, "load64", [p])
+            ends[b] = now
+    for b in 0..nb
+        for e in 0..g.blocks[b].term.targets.len()
+            t := g.blocks[b].term.targets[e]
+            if knows[t] and preds[t].len() > 1
+                g.blocks[b].term.args[e].push(ends[b])
+    for b in 0..nb
+        if knows[b] and preds[b].len() > 1
+            g.blocks[b].params.push(starts[b])
+    for v in 0..repl.len()
+        mut r := repl[v]
+        while repl[r] != r
+            r = repl[r]
+        repl[v] = r
+    if g.blocks.any(|b| b.term.args.any(|e| e.contains(-1)))
+        g.name = "!trap"
+        return
+    rename(mut g, repl)
+
+
+fn bp_tidy_old(mut g Func)
+    defs := defs_of(g)
+    mut repl := [v for v in 0..g.vals.len()]
+    for b in 0..g.blocks.len()
+        mut held := Map[int, int]()
+        mut data := Map[int, int]()
+        mut dead := Set[int]()
+        for k in 0..g.blocks[b].insts.len()
+            i := g.blocks[b].insts[k]
+            if i.op == "prim" and (i.name == "store64" or i.name == "load64")
+                if h := bp_header(g, defs, i.arg(0))
+                    if i.name == "store64" and h.1 == 0
+                        if before := held.get(h.0)
+                            dead.add(before)
+                        held[h.0] = k
+                        continue
+                    if i.name == "load64" and h.1 == 16
+                        if before := data.get(h.0)
+                            repl[i.dst] = before
+                            dead.add(k)
+                        else
+                            data[h.0] = i.dst
+                        continue
+            if not bp_silent(g, defs, i)
+                held.clear()
+            if data.len() > 0 and data.keys().any(|x| bp_forgets(g, defs, x, i))
+                data.clear()
+        if dead.len() > 0
+            g.blocks[b].insts = [
+                g.blocks[b].insts[k]
+                for k in 0..g.blocks[b].insts.len() if not dead.contains(k)
+            ]
+    rename(mut g, repl)
+
+
+fn bp_prim_old(mut g Func, b int, name str, args List[int]) int
+    v := bp_value(mut g, Ty.Int)
+    mut i := inst(v, "prim", args)
+    i.name = name
+    g.blocks[b].insts.push(i)
+    v
PATCH_END
