# The shards of a suite must have run every item exactly once: all N shards reported, one shared total, and the ran counts
# add up. Input: the `SHARD ` lines of the suites' logs. Prints one line per problem; no output means covered.
# Used by mac-gate.sh (one run) and fanout.sh merge (shards from several containers).
{ split($3, a, "/"); k = $2; n[k] = a[2]; seen[k, a[1]]++; cnt[k]++; sum[k] += $7; tots[k] = tots[k] " " a[1] ":" $5; if ($7 == 0) zero[k] = zero[k] " " a[1]; if (!(k in tot)) tot[k] = $5; else if (tot[k] != $5) mism[k] = 1 }
END { for (k in n) { if (zero[k] != "") print k ": shard" zero[k] " ran 0 items"; if (cnt[k] != n[k] || sum[k] != tot[k] || mism[k]) print k ": " cnt[k] " of " n[k] " shards, ran " sum[k] " of " tot[k] " (totals, shard:total:" tots[k] ")"; for (j = 0; j < n[k]; j++) if (seen[k, j] != 1) print k ": shard " j " ran " seen[k, j] + 0 " times" } }
