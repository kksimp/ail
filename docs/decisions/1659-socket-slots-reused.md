# 1659. Native: a closed socket's table slot is used again

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (`std.net`), native runtime
- **Spec rules:** none changed (std.net.12 already says every operation after `close` fails with kind `closed`)
- **Criterion that decided:** speed (memory of a long-running server); no observable change, so a tie on the others

## Context

A `net.Conn` or `net.Listener` holds a handle, the index of its socket object in one table. `close` takes the object out of the table, but the index was never used again, so the table grew by 8 bytes for every socket ever made. A server at 40,000 short connections a second reached a table of 128 MB in three minutes, and each doubling left a dead copy for the collector (#2830).

## Decision

1. A handle is its slot (low 32 bits) plus a count of the slot's earlier sockets (the 31 bits above). A slot's first socket has count 0. `net_obj` finds an object only when the whole handle matches, so a stale handle still finds nothing.
2. The list of open handles in the table's entry 0 also keeps, after the open ones, the last handle of each free slot. A new socket takes the first of them, one count on; only when there is none does the table grow. Making and closing a socket stay constant-time, with no second list.
3. The object has its handle before the table shows it (a releasing store), because a stale handle's `net_obj` reads the object without the lock.
4. A readiness set's tag stays the handle, now 64 bits. On x86-64 Linux `ready.ail` kept 32 of `epoll_event`'s 64 data bits; it keeps all of them.

## Consequences

- The table has as many slots as there were sockets open at once. It does not shrink after a peak.
- The count wraps after 2^31 sockets in one slot. A stale handle would reach a later socket only if exactly a multiple of 2^31 sockets had used its slot since.

## Rejected alternatives

- **Slots reused with no count:** a stale `Conn` would read or write another client's connection.
- **The slot as the readiness tag** (as e57db6d3 had it): an event queued for a closed connection would name the slot's next one, and each use must turn the slot back into a handle.
- **A map from handle to object:** a hash lookup on every socket operation, where a slot is an index.
