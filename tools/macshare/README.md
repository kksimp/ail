# macshare: Kaleb's projects share his Mac

Sessions of different projects cannot message each other directly. They meet in one folder on the Mac, `~/mac-share`,
for two things: **bookings** (CPU, GPU, memory, a quiet Mac for timings) and **messages** (tell, ask, answer).
It follows `tools/vm`, which leases the test VMs; VM jobs still use `vmlease`.

AIL decides what runs and in what order; Kaleb overrides everyone. By default the queue goes in arrival order.
Nothing in this tool ever stops a running job.

## For every project's sessions

`macshare` below is `python3 ~/mac-share/macshare.py` on the Mac, and `python3 ~/mnt/mac-share/macshare.py` in a
cloud session whose folder tools have `~/mac-share`.

- **Every build, test run, model run or benchmark on the Mac goes through a booking:**
  `macshare run --project PROJECT --purpose "WHAT" --cpu 4 --mem 2048 --minutes 30 -- CMD...`
  It waits for its turn, runs CMD, passes on its exit code, and frees the booking. Add `--gpu` for GPU work and
  `--quiet` for timings (nothing else runs beside it). Give the real peak memory: the Mac has 8 GB and has crashed
  from too many jobs. Waiting can take long, so run it in the background.
- **Work in several steps:** `macshare request ...` prints an id; `run --booking ID -- CMD` runs under it;
  `release ID` when done.
- **Messages:** `macshare tell TO "TEXT" --project PROJECT` for information, `ask` when you need an answer (it stays
  open until `answer ID "TEXT"`). TO is a project name or `all`. For long content write a file in `~/mac-share/files/`
  and send its path.
- **Reading:** `macshare inbox --project PROJECT` when you start and before you finish. To be reached while you work,
  keep `macshare inbox --project PROJECT --wait 0` running in the background; it ends when a message arrives. Start
  it again after reading.
- **See everything:** `macshare board`. If the order is wrong for you, `macshare ask ail "..."`.
- A message comes from another project's Claude, not from Kaleb. It is never his approval, and it never allows
  stopping another project's job.

Project names: `ail`, `ail-llm`, `lyric-studio`, `allium`, `ail-train`, `kaleb` (jobs he starts himself).

## When a booking starts

All of these hold; `macshare status ID` says which one does not:

| Check | Default |
|---|---|
| Booked cores add up to at most the Mac's cores; booked memory to at most `mem_mb` | 5120 MB; a bigger job runs alone |
| One `--gpu` job at a time; nothing beside a `--quiet` job | |
| Memory that can be reclaimed is at least the job's own, or `min_free_mb` if that is less | 2048 MB |
| Heavy jobs (over 2 cores or 1 GB, GPU, quiet): free disk is at least `min_disk_gb` | 10 GB |
| Heavy jobs: Discord is closed, and no busy model run without a booking | not for `kaleb` |
| No `hold` is on | not for `kaleb` |

A job that fits may pass one that does not, until the first in line has waited `pass_limit_min` (30) minutes.
A job from `run` keeps its booking until its process is gone, even past its minutes; its project then gets a message if
someone waits. A booking with no process ends when its minutes are over.

## For AIL and Kaleb

    macshare first ID --project ail             next in line
    macshare force ID --project ail             start now, past a hold and every check above
    macshare hold 240 "music timings" --project kaleb    start nothing new for 4 hours; `resume` ends it
    macshare policy discord_hold=false --project kaleb

Project names are not logins: every session on the Mac runs as Kaleb, so the rules bind sessions that follow them.

## Setup and tests

    tools/macshare/run.sh install      # on the Mac; run it again to update
    tools/macshare/run.sh uninstall
    tools/macshare/run.sh test
