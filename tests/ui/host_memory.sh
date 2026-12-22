#!/usr/bin/env bash
# Checks that a std.app host's memory stays level while a program sends new pixels for one `Bitmap` id over and over
# (std.app.3: the host keeps the last picture of an id, not every one). No AIL toolchain; macOS and Linux.
#   tests/ui/host_memory.sh HOST [ARGS...]
# Sends 300 pictures of 512 by 512. The host may grow by 200 MB after the first 50; it is stopped at 1,500 MB, so a
# leak can't fill the machine. Prints `host memory: GREEN ...` or `host memory: RED ...`.
set -u
[ $# -ge 1 ] || { echo "usage: host_memory.sh HOST [ARGS...]"; exit 2; }
n=300; warm=50; grow=200; cap=1500
tmp="$(mktemp -d)"; pid=""; feeder=""
finish() {
  [ -z "$feeder" ] || kill "$feeder" 2>/dev/null
  [ -z "$pid" ] || kill "$pid" 2>/dev/null
  rm -rf "$tmp"
}
trap finish EXIT
# Two pictures in turn, random so that the system can't shrink the pages; the lines are ready before the host starts.
for i in 0 1; do
  {
    printf '%s' '{"v":1,"t":"view","title":"memory","focus":"","tree":{"kind":"Canvas","id":"c","w":256,"h":256,"ops":[{"kind":"Bitmap","x":0,"y":0,"w":256,"h":256,"id":"p","pw":512,"ph":512,"data":"'
    head -c 1048576 /dev/urandom | base64 | tr -d '\n'
    printf '%s\n' '"}]}}'
  } >"$tmp/line$i"
done
out="$tmp/out"; : >"$out"; mkfifo "$tmp/in"
"$@" <"$tmp/in" >"$out" 2>"$tmp/err" &
pid=$!
exec 3>"$tmp/in"
# The rest waits until the memory after the first pictures has been read.
(i=0; while [ $i -lt $n ]; do
  if [ $i = $warm ]; then until [ -e "$tmp/go" ]; do sleep 0.1; done; fi
  cat "$tmp/line$((i % 2))" || exit; i=$((i + 1))
done) >&3 2>/dev/null &
feeder=$! # the input stays open here, so the host doesn't exit after the last picture
mb() { local k; k="$(ps -o rss= -p "$pid" | tr -d ' ')"; echo $((${k:-0} / 1024)); }
# std.app.40: `frame` in a `presented` event counts view lines; a host may show several lines as one frame.
shown() { local f; f="$(grep '"presented"' "$out" | tail -n 1 | sed 's/.*"frame":\([0-9]*\).*/\1/')"; echo "${f:-0}"; }
base=""; now=0; peak=0; seen=0
for _ in $(seq 1 600); do
  seen="$(shown)"
  kill -0 "$pid" 2>/dev/null || break
  now="$(mb)"
  [ "$now" -le "$peak" ] || peak=$now
  if [ -z "$base" ] && [ "$seen" -ge $warm ]; then sleep 1; base="$(mb)"; : >"$tmp/go"; fi
  if [ "$now" -gt $cap ]; then echo "host memory: RED $now MB after $seen pictures; stopped"; exit 1; fi
  [ "$seen" -lt $n ] || break
  sleep 0.2
done
if [ "$seen" -lt $n ]; then echo "host memory: RED only $seen of $n pictures were read"; tail -n 5 "$tmp/err"; exit 1; fi
if [ $((now - base)) -gt $grow ]; then echo "host memory: RED $base MB after the first pictures, $now MB after $n"; exit 1; fi
echo "host memory: GREEN $base MB after the first pictures, $now MB after $n, peak $peak MB"
