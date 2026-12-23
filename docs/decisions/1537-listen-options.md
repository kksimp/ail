# 1537. Listener options: backlog, shared ports and handing a listener over

- **Status:** Accepted; point 2 amended 2026-12-10 (#2523); point 4 amended 2026-12-23
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.103](../spec/17-std.md)

## Context

`net.listen(addr)` opens a TCP listener with a fixed backlog of 128 and no other choice. A production web server needs
three more things, all listed in the Allium web server's v1 spec (section 5.4):

- a **larger backlog**, so a burst of connections is queued by the kernel instead of refused (nginx uses 511);
- **shared ports** (`SO_REUSEPORT`), so several processes or listeners can serve one port, and a new process can bind
  it while the old one still runs;
- **handing a listening socket to a new process**, so a server upgrades its own binary without refusing a single
  connection (nginx's binary upgrade, systemd socket activation, Envoy's hot restart).

## Decision

1. **`net.listen_with(addr, opts)`**, with `opts` a `ListenOptions` made by `net.listen_options()` and changed field by
   field, as `net.options()` and `proc.options()` are. Fields: `reuse_port` (false), `backlog` (511), `fd` (-1). New
   needs become new fields, not new functions.
2. **`listen` keeps its backlog of 4096** ([ADR 1516](1516-tasks-park-on-their-worker.md) point 6, capped by the
   kernel); `listen_options()` defaults to nginx's 511. *Amended 2026-12-10 (#2523):* this point first said 128, and
   the merge of this change put 128 back over ADR 1516's 4096. Under a burst of connects a full queue of 128 drops SYNs
   (each waits seconds to retry) and, with SYN cookies, can drop the last ACK of a connection the client already
   holds as open, which then never reaches `accept`: `task_park_net` hung on a loaded 3-core Linux host.
3. **`fd` adopts an inherited listening socket**, checked so a wrong number fails clearly instead of failing on the first
   `accept`: it must be a stream socket (`SO_TYPE`) that listens (`SO_ACCEPTCONN` on Linux; macOS has no such option, so
   there `listen(2)` is called again, which keeps a listening socket listening and refuses a connected one). **`l.fd()`** gives a listener's descriptor to pass on.
4. **No new inheritance mechanism.** The runtime opens sockets without close-on-exec, so on Linux and macOS a child
   started with `std.proc` already holds them; the spec now states that, and the handoff is "pass `l.fd()` in an
   argument or the environment".
5. **Windows says no clearly**: `reuse_port` and `fd` fail with kind `other`. Windows has no `SO_REUSEPORT`, and its
   socket handover (`WSADuplicateSocket`) needs a protocol between the two processes; a later ADR can add it.

## Rejected alternatives

- **Separate functions** (`listen_shared`, `listen_fd`, `listen_backlog`): each new option would double the TLS forms
  as well.
- **An address syntax** such as `"fd:3"`: hides a different operation in a string, and is easy to build by accident
  from untrusted input.
- **Lowering `listen`'s backlog back to 128**: rejected by the 2026-12-10 amendment; ADR 1516 had already raised it,
  and a backlog the kernel caps costs nothing until it is used.
- **Close-on-exec plus an explicit "inherit these" list in `proc.options()`**: the cleaner long-term model, but it
  changes what every child process gets today; it belongs in its own decision.

## Consequences

- Allium can run several workers on one port and replace its own binary without dropping connections, on Linux and
  macOS.
- TLS listeners keep their own constructors; a TLS form of `listen_with` follows when a program needs one.

## Amendment 2026-12-23: only listeners and UDP sockets stay open in children

Point 4 held for every descriptor: a child of `proc.run` or `proc.start` also got each file the program had open
(`fs.fd_open`, a database file) and each connection, accepted or made. A child could read the file, and a connection
the program closed stayed open for its peer until the child ended (a web server that starts a helper per request holds
every other client's connection that way). A security review found it; the handoff this ADR is for needs none of it.

- Files and connections (TCP, Unix-domain, the DNS client's socket) are close-on-exec: `O_CLOEXEC` on open,
  `SOCK_CLOEXEC` on `accept4`, `FD_CLOEXEC` set on a new connecting socket and on an accepted one on macOS. On Windows
  no socket handle is inheritable (nothing adopts one there, point 5).
- Listeners and UDP sockets are unchanged: they stay open in children, detached ones included (`std.net.103`,
  `std.net.118`, ADR 1545).
- Spec: `std.proc.1` states what a child gets. Test: `tests/cases/sec_proc_child_fds.ail`.

Rejected: closing every descriptor above 2 in the child (it would end the listener handoff), and the explicit
"inherit these" list, which is still its own decision.
