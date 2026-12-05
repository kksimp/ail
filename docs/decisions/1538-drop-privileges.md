# 1538. Dropping root after binding: `proc.drop_privileges`

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.proc.16](../spec/17-std.md)

## Context

A web server binds ports 80 and 443, which needs root on Linux and macOS, and must not keep root while it parses
requests from the internet. nginx, Caddy and every other production server start as root, bind, and then switch to an
ordinary user. The Allium web server's v1 spec (section 5.4) asks the standard library for that switch. AIL had no way
to change the user of a running program.

## Decision

1. **`proc.drop_privileges(user, group) ! ProcError`.** Names or numbers; `group` `""` is the user's primary group.
   Names come from `/etc/passwd` and `/etc/group` on Linux (the runtime links no C library there) and from
   `getpwnam`/`getgrnam` on macOS, which also see directory-service users.
2. **The order is the safe one and fixed:** supplementary groups become the one group, then `setgid`, then `setuid`. A
   caller can't get it wrong.
3. **Checked, not assumed.** After the switch the real and effective ids must be the new ones and `setuid(0)` must
   fail; anything else traps, because a server that believes it dropped root but didn't is the failure this call
   exists to prevent.
4. **Linux traps when more than one thread runs.** The Linux system calls change one thread's credentials (the C
   library hides this by signalling every thread). The runtime does not do that dance; instead the call must come
   before any task or server thread starts, which is where a server calls it anyway (right after `net.listen`). The
   thread count comes from `/proc/self/status`.
5. **Dropping to the current user is a no-op**, so one program runs unchanged as root or not.
6. **Windows fails with kind `other`.** Windows services get their account from the service manager, not from the
   program.

## Rejected alternatives

- **Separate `setuid`/`setgid` functions:** every caller would have to know the order and the checks, and a wrong order
  (user first) leaves the group as root's.
- **Changing every thread on Linux** (the C library's broadcast): a signal handler and a rendezvous in the runtime for
  a call that belongs at startup. The trap makes the misuse loud instead.
- **Doing it in the configuration of the process manager only** (systemd `User=`): servers that bind privileged ports
  themselves, and hand listeners to new versions of themselves, need it in the program.

## Consequences

- Servers call `net.listen` (or `listen_with`) as root, then `proc.drop_privileges("www", "")`, then start serving.
- Test: `tests/native/run/proc_drop_privileges.ail` (unknown names, the same-user no-op, and a child dropping to
  `nobody`, which succeeds as root and is refused otherwise).
