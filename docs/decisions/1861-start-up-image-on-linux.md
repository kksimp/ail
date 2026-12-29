# 1861. Linux programs keep their constants in a start-up image too

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); found in Lyric Studio's tool and Ail-LLM, which
  computed the tables of `std.unicode` at every start; not syntax
- **Topic:** Native backend: start-up
- **Spec rules:** none (no language behaviour changes; [native-abi.md §12](../design/native-abi.md))
- **Extends:** [ADR 1191](1191-start-up-image-for-constants.md) (macOS)
- **Extended by:** [ADR 1866](1866-start-up-image-on-windows.md) (Windows)

## Context

ADR 1191 computes a program's constants when it is built and keeps the finished objects in the executable, on macOS
only. On Linux every start still computed them. A program that uses `std.unicode`, directly or through `std.kit`,
`std.validate` or `std.postgres`, ran 44.6 million instructions before `main`; Lyric Studio's tool ran 110 million.

## Decision

- `ail build` on Linux makes the image as on macOS, for both processors, with and without the C library. The walk, the
  shapes, the layout and the loading are ADR 1191's; only the ELF writer is new to it.
- The image is the front of the read-write segment, padded at its own front to whole pages, so that it ends where the
  globals begin and the runtime finds it as before.
- A program lowered for an image looks at the 8 bytes before its globals. On macOS they are always mapped. In an ELF
  file nothing would be, so a program whose image could not be made gets 16 zero bytes there.
- A program with no computed constant, a cross build, and a build with `AIL_OPT_OFF=constimage` give the bytes they gave
  before.

## Measured

Cloud Linux x86-64, median of 200 or more starts, each program built by one compiler with the image and with
`AIL_OPT_OFF=constimage`:

| Program | Start, without | Start, image | Memory, without | Memory, image | Executable, without | Executable, image |
|---|---|---|---|---|---|---|
| hello (no constant) | 0.39 ms | the same bytes | | | | |
| one call of `unicode.nfc` | 3.64 ms | 0.55 ms | 3.2 MB | 1.4 MB | 612 KB | 1.36 MB |
| Lyric Studio's tool | 8.4 ms | 1.05 ms | 16.9 MB | 8.0 MB | 24.2 MB | 26.1 MB |
| Ail-LLM (usage text) | 11.5 ms | 1.8 ms | 24.1 MB | 21.5 MB | 55.3 MB | 58.2 MB |
| Allium (usage text) | 1.26 ms | 1.10 ms | 6.8 MB | 6.7 MB | 7.43 MB | 7.52 MB |

The compiler builds itself to the same bytes twice in a row. On ARM64 the three test programs were built by an ARM64
compiler and run under emulation, with the same output; times there are not measured.

## Rejected alternatives

- **Count the steps of a constant in line** (ct.eval.3) instead of by a call. It would save about half of the time, at
  every start; the image saves nearly all of it.
- **Compute each constant when it is first read.** Every read of a constant would test a flag, also in hot loops, and a
  constant that traps would trap in the middle of the program instead of before `main`.
- **Windows in the same change.** The PE writer keeps the globals in a section without file data, and the program that
  writes the image must run on Windows to test it. It can follow with the same runtime code.
- **An image for cross builds.** The constants are computed by running the program, which the building host can't do.
