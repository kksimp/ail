# VM leases: sharing ail-linux and ail-win across projects

Kaleb's two test VMs (ail-linux 192.168.4.145, ail-win 192.168.4.148, on the TrueNAS host 192.168.4.168) are shared
by every project. Sessions in different projects cannot message each other, so they coordinate through one folder on
the Mac, `~/vm-lease`, and a broker that owns it.

- **Clients** (any session, any project) only drop new files into `~/vm-lease/inbox/` with `vmlease.py`. They never
  edit shared state and never delete, so a cloud session can ask through its folder tools with no session on the Mac.
- **The broker** (`vmlease.py tick`, a launchd agent on the Mac every 15 s) is the only writer of `state.json` and
  `log.txt`. It grants leases, expires them, and powers the VMs through the TrueNAS API with the Keychain key.
- No human is needed in the normal case. Installing the broker is Kaleb's standing approval for VM switches; he can
  pause auto-approve, approve, revoke, or change the policy at any time.

Why the Mac and not the `ailshare` share or a git repository: the VMs are reachable only from the LAN, so every
project's VM work already runs through the Mac; the TrueNAS key is in the Mac's Keychain; and a single writer on a
local disk needs no cross-machine locking. `~/vm-lease` is outside `~/Documents` because macOS keeps launchd jobs
out of `~/Documents`.

## Policy (defaults; `vmlease policy KEY=VALUE` changes them)

| Key | Default | Meaning |
|---|---|---|
| `auto_approve` | true | grant in arrival order when the VM is free; false (`pause`) waits for `approve` |
| `one_vm` | true | only one VM runs: the other is shut down to start the asked one, never while it holds a lease |
| `idle_check` | true | never shut down a VM that is busy with no lease (Linux 1-minute load >= 0.7, so one busy thread counts; Windows CPU >= 30%) |
| `default_minutes` / `max_minutes` | 60 / 240 | a lease's length; `extend` is refused while someone waits |
| `heartbeat_timeout_min` | 20 | a lease that has sent a heartbeat and then goes quiet this long is reclaimed |
| `queue_ttl_min` | 120 | a queued ask nobody refreshes this long is dropped |
| `start_timeout_min` | 15 | after this, a lease whose VM does not answer ssh is flagged on `list` |

## Setup (once, on the Mac, from the ail repository root)

    tools/vm/run.sh install

It copies `vmlease.py` to `~/vm-lease`, starts the broker, and prints `list`. If macOS asks whether `security` may
read the Keychain item `truenas-api-key`, choose Always Allow. For cloud sessions that use folder tools, add
`~/vm-lease` to each project's approved folders on this Mac. `tools/vm/run.sh status` shows the state;
`tools/vm/run.sh uninstall` stops the broker. Once installed, nothing calls `runner-tools/scripts/vm-switch.sh` any
more.

## Kaleb's overrides

    python3 ~/vm-lease/vmlease.py list            who holds what, the queue, power
    python3 ~/vm-lease/vmlease.py pause | resume  auto-approve off or on
    python3 ~/vm-lease/vmlease.py approve ID      grant ID next, ahead of the queue
    python3 ~/vm-lease/vmlease.py revoke linux    end a lease now
    python3 ~/vm-lease/vmlease.py policy one_vm=false   when both VMs fit in RAM together

## Instructions for every project's lanes (paste this block)

> **Test VMs (ail-linux, ail-win) are shared by all of Kaleb's projects. Use them only under a lease.**
> A broker on Kaleb's Mac grants leases and powers the VMs; you never switch, start or stop a VM yourself and never
> call the TrueNAS API or `vm-switch.sh`. Only one VM runs at a time, so asking for one may shut the other down
> once nobody holds it.
>
> - **A job on the Mac** (the runner or a Mac session): wrap the whole job, so the lease ends with it.
>   `python3 ~/vm-lease/vmlease.py run linux --project PROJECT --session LANE --purpose "WHAT" --minutes 90 -- bash job.sh`
>   It waits its turn, starts the VM, sets `$VM_IP`, sends heartbeats, and releases when the job exits. Exit 3 means
>   not granted within `--timeout` minutes (default 120). Use `win` for ail-win.
> - **Holding a VM across several jobs or turns**: ask once, then run each job under that lease.
>   `python3 ~/vm-lease/vmlease.py request linux --project PROJECT --session LANE --purpose "WHAT" --minutes 120`
>   prints an ID; `vmlease.py status ID` says queued (position), starting, ready, or ended;
>   `vmlease.py run --lease ID -- bash job.sh` runs a job under it; `vmlease.py release ID` when you are done.
>   From a cloud session use your folder tools on `~/vm-lease` (path `~/mnt/vm-lease/vmlease.py` there); the request
>   and status commands need no Mac session.
> - **Rules**: one lease per piece of work, the shortest that fits (at most 240 minutes); release as soon as you are
>   done; do not hold a VM "just in case". `vmlease.py list` shows who holds what. If you need a VM urgently, say
>   so to Kaleb; only he approves, revokes or changes the policy.

## Measurements behind `one_vm`

See the pull request that added this folder: on the 4-core, 15.5 GB host the two VMs fit together only at about
5 GB each, and running both busy shares 4 cores between them.

## Tests

    tools/vm/run.sh test     # 11 scenarios against a fake TrueNAS and a fixed clock (VMLEASE_FAKE=1, VMLEASE_NOW)
