# 1664. A child process on a terminal

- **Status:** Accepted
- **Date:** 2026-12-21
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** standard library: processes (`std.proc`, ADRs 0424-0425, 1213)
- **Spec rules:** [std.proc.23, std.proc.24, std.proc.25, std.proc.26](../spec/17-std.md)

## Context

The editor ail-edit wants a terminal panel: a shell, a build or a full-screen tool running inside the window.
`proc.start` gives a child pipes, and on pipes programs drop colour, prompts and line editing, hold their output back
in blocks, and refuse to draw a screen. The child needs a pseudo-terminal: `/dev/ptmx` on Linux and macOS, ConPTY on
Windows. The project asked for `proc.start_pty(cmd, args, cols, rows)`, raw bytes in and out, and a resize call.

## Decision

1. **`proc.start_pty(cmd, args, opts RunOptions, cols, rows) Child ! ProcError`** returns the `Child` that `start`
   returns. `wait`, `kill`, `task.select`, `recv_for`, `Child.pid` and the functions on a process id work unchanged,
   so there is one kind of child to learn. The options come along because a terminal panel sets `cwd` first of all.
   Columns come before rows, as in `term.Size`.
2. **`c.out` gives pieces, not lines.** A prompt has no line end, so lines would hold it back until the next one.
3. **Pieces are `str` with whole characters.** A terminal's output is text with escape sequences, and a reader that
   got bytes would have to join characters split between reads itself, a bug that shows only now and then. Valid
   UTF-8 passes unchanged and invalid bytes become U+FFFD, which is what a terminal draws for them.
4. **`c.err` is closed from the start:** a terminal has one output.
5. **`c.stdin.close()` types the end-of-input key.** A terminal can't be half closed, and a program that reads to the
   end of its input still ends when its `Child` is used as one on pipes is. On Windows the input pipe itself stays open
   until the child has ended: a pseudo console whose input closes ends its programs at once, as when a window is closed.
6. **`proc.resize(c, cols, rows)`** lends the child. On a child with pipes it traps: that is a mistake in the program,
   not a condition of the system.
7. **`TERM=xterm-256color`** replaces the inherited value, which describes the terminal this program runs in, if any
   (a windowed program has none). `opts.env` overrides it.
8. **Windows** finds the ConPTY calls with `GetProcAddress`, so programs still start on systems without them.
   `ClosePseudoConsole` waits, before Windows 11 24H2, until its last output has been read, so it runs on a thread of
   its own while the program reads, and the child counts as ended only when the output has.

No new syntax.

## Rejected alternatives

- **`Channel[bytes]` streams:** needs a second child type with its own `wait` and `kill`, to carry bytes that no
  terminal can draw. `piece.to_bytes()` gives bytes where a parser wants them.
- **A separate `Pty` type or a `std.pty` module:** the same calls again under other names.
- **`cols` and `rows` in `RunOptions`:** they would mean nothing for `run_with`, `start_with` and `start_detached`,
  and setting only one of them would need a rule.
- **`resize(pid, cols, rows)`, as `terminate` takes a process id:** the terminal belongs to the `Child`, not to the
  process, and finding it by id needs a table of open terminals.
- **winpty for older Windows:** an outside program (ADR 0009).

## Consequences

- Runtime in `compiler/rt/native/proc_pty.ail`; `proc.ail` and `win.ail` ask its `PS_PTY` word where the two kinds of
  child differ.
- A program that shows a terminal still interprets the escape sequences itself; `std` has no terminal emulator.
- A recording (`ail run --record`) stops a replay at `start_pty`, as it does at `start_with`.
- On Windows a resize ends a waiting `read` of Git's `sh` with an error (status 128), even when nothing is typed for
  three seconds; a program that reads the console itself still gets what is typed afterwards. This is that shell's
  behaviour, so the runtime does nothing about it.
- Tests: `tests/native/run/proc_start_pty.ail`, `tests/cases/std_proc_pty_size.ail` and
  `tests/cases/std_proc_resize_pipes.ail`.
