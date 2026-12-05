# 1537. Listener options: backlog, shared ports and handing a listener over

- **Status:** Accepted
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
2. **`listen` keeps its backlog of 128**, so no existing program changes; `listen_options()` defaults to nginx's 511.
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
- **Raising `listen`'s backlog**: a silent change for every existing server; programs that want more ask for it.
- **Close-on-exec plus an explicit "inherit these" list in `proc.options()`**: the cleaner long-term model, but it
  changes what every child process gets today; it belongs in its own decision.

## Consequences

- Allium can run several workers on one port and replace its own binary without dropping connections, on Linux and
  macOS.
- TLS listeners keep their own constructors; a TLS form of `listen_with` follows when a program needs one.
