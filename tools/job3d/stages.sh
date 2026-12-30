#!/bin/bash
# The stages of a run with AIL_3D_STAGES=1: the middle over its pictures, ms.
# tools/job3d/stages.sh FILE     (FILE: the run's standard error)
# "map", "main" and so on: how long that pass's points and its pixels took, from their beginning to their end.
# "points" and "pixels": the time in which any pass of the picture worked on its points, and on its pixels.
# "gap": from the end of the picture before to the beginning of the main pass's points (below 0: they overlap).
# "wait": from the end of the shadow map's pixels to the beginning of the main pass's points.
# "period": from the end of one picture to the end of the next.
grep '^std.gfx3d stages: .*; tick ' "$1" | sed 's/^std.gfx3d stages: //' | awk -F'; ' '
function union(k,   i, j, a, b, n, at, sum) {   # of the spans begin[k, i] to end[k, i]
  n = count[k]
  for (i = 2; i <= n; i++) for (j = i; j > 1 && begin[k, j] < begin[k, j - 1]; j--) {
    a = begin[k, j]; begin[k, j] = begin[k, j - 1]; begin[k, j - 1] = a
    b = end[k, j]; end[k, j] = end[k, j - 1]; end[k, j - 1] = b }
  at = 0; sum = 0
  for (i = 1; i <= n; i++) { a = begin[k, i] > at ? begin[k, i] : at; if (end[k, i] > a) { sum += end[k, i] - a; at = end[k, i] } }
  return sum }
NR > 20 {
  split($NF, t, " "); ms = t[2] / 1000000
  count[1] = 0; count[2] = 0; last = 0; main = 0; map = 0
  for (n in v) delete v[n]
  for (n in p) delete p[n]
  for (i = 1; i < NF; i++) {
    split($i, s, " ")
    if (s[2] > 0 && s[3] > s[2]) { v[s[1]] += s[3] - s[2]; c = ++count[1]; begin[1, c] = s[2]; end[1, c] = s[3] }
    if (s[4] > 0 && s[5] > s[4]) { p[s[1]] += s[5] - s[4]; c = ++count[2]; begin[2, c] = s[4]; end[2, c] = s[5]; if (s[5] > last) last = s[5] }
    if (s[1] == "main" && !main) main = s[2]
    if (s[1] == "map" && s[5] > map) map = s[5]
  }
  for (n in v) print n "-points", v[n] * ms
  for (n in p) print n "-pixels", p[n] * ms
  print "all-points", union(1) * ms; print "all-pixels", union(2) * ms
  if (main && before) print "gap", (main - before) * ms
  if (main && map) print "wait", (main - map) * ms
  if (last && before) print "period", (last - before) * ms
  before = last
}' | sort -k1,1 -k2,2n | awk '
function tell() { if (n) printf "%s %.3f\n", key, held[int((n + 1) / 2)] }
$1 != key { tell(); key = $1; n = 0 }
{ held[++n] = $2 }
END { tell() }'
