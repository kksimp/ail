# 1866. Windows programs keep their constants in a start-up image too

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the last of the three systems; not syntax
- **Topic:** Native backend: start-up
- **Spec rules:** none (no language behaviour changes; [native-abi.md §12](../design/native-abi.md))
- **Extends:** [ADR 1191](1191-start-up-image-for-constants.md) (macOS), [ADR 1861](1861-start-up-image-on-linux.md) (Linux)

## Context

ADR 1191 computes a program's constants when it is built and keeps the finished objects in the executable. It did so on
macOS, then on Linux. On Windows every start still computed them, mostly the tables of `std.unicode`.

## Decision

- `ail build` on Windows makes the image as on the other two. The walk, the shapes, the layout and the loading are
  ADR 1191's; only the PE writer is new to it.
- The image is the front of the writable section, padded at its own front to whole pages, and the globals follow it in
  the section's zero-filled rest. The section is then an ordinary `.data` (initialised data, read and write) instead of
  `.bss`. The program has four sections either way, with usual names and flags, and nothing in it is both writable and
  executable.
- The pointers in the image are offsets, and the program adds the address where it finds the image. So it needs no base
  relocations and doesn't depend on where Windows puts the program. AIL's programs have a fixed address today
  ([ADR 0597](0597-pe-executables-for-windows.md)); this keeps working if that changes.
- A program without an image needs no zero bytes before its globals, as on Linux: the import table's last page is there.
- The program that writes the image is made and run in `fs.temp_dir()`, which on Windows is `TEMP`. When it can't be
  written, started or read back, for example because a virus scanner stops it, the build goes on without an image and the
  program computes its constants, as before. `AIL_IMAGE_WHY=1` prints the reason.
- A program with no computed constant, a cross build, and a build with `AIL_OPT_OFF=constimage` give the bytes they gave
  before.

## Measured

Under Wine 9 on cloud Linux x86-64, median of 150 starts, each program built by one Windows compiler with the image and
with `AIL_OPT_OFF=constimage`. Wine itself takes about 34 of the milliseconds (the start of a program with no constant),
so only the difference counts.

| Program | Start, without | Start, image | Executable, without | Executable, image |
|---|---|---|---|---|
| hello (no constant) | 33.9 ms | the same bytes | 161 KB | |
| one call of `unicode.nfc` | 40.0 ms | 36.0 ms | 580 KB | 1.27 MB |
| Lyric Studio's tool | 83.2 ms | 76.4 ms | 23.7 MB | 25.6 MB |

On Windows 10.0.26200 (4 cores), median of 60 starts: `unicode.nfc` once 22.5 to 17.4 ms. The tests `const_image.ail` (78.7 to
79.3), `regex.ail`, `http_router.ail` and `json.ail` start as fast as before: they have almost no constants to compute
(0.1 ms at most). Windows' own scanner reported nothing.

484 of the 498 test programs and examples whose constants an image holds were built both ways and run under Wine: the
same output and exit status, except for one that `ail check` refuses. ARM64 Windows is written by the same code and was
not run.

## Rejected alternatives

- **Pointers that are already right in the file.** With a fixed address the build could write them, and no page would be
  changed at the start. It would tie the image to that address, and to base relocations once programs can move.
- **A section of its own for the image.** The globals must follow it, and an unusual section name or a fifth section is
  what virus scanners look at.
- **An image for cross builds.** The constants are computed by running the program, which the building host can't do.
