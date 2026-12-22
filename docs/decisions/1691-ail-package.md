# 1691. `ail package`: an app people can install

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 22 — Tools
- **Spec rules:** `tool.package.1` to `tool.package.7` ([22-tools.md](../spec/22-tools.md)); `mod.pkg.2`, `mod.pkg.14` ([12-modules.md](../spec/12-modules.md))
- **Builds on:** [ADR 0838](0838-std-app-native-windows.md), [ADR 1644](1644-std-app-launcher-mode.md)

## Context

A finished `std.app` program is three programs: itself, the window host and the sound host. To give it to
someone else, each app wrote its own bundle script (kksimp/ail#2903). Such a script has to know where the
hosts are built, which environment variables they read, how launcher mode works and how to make icons.

## Decision

1. One command, `ail package`, with one form of result per system: a `.app` in a zip, a directory with an
   installer in a zip, and a directory with an installer in a tarball.
2. What it needs is one `app` line in `ail.pkg`, in the manifest's own form. The compiler checks it, so
   a mistake has a position and a rule, and `ail pkg app` prints it as JSON. The manifest keeps one parser.
3. The command is a program in AIL, `tools/ailpackage`, as `ail try` and `ail merge` are. The compiler gains
   only the manifest line.
4. A package is made on its own system. The hosts are Swift, C with GTK, and C#, and only their own
   systems compile them. `--dry-run --target OS` shows any package anywhere, which is also how the tests check it.
5. On Windows a small C# program starts the app. A program AIL builds is a console program with no
   resources, so without this a console window would open and there would be no icon. The C# compiler ships
   with Windows, and the hosts need it already.
6. Launcher mode sets `AIL_AUDIO_HOST` and `AIL_APP_FILES` when the bundle has them. It is the only change to a host.
7. An app finds its files with `AIL_APP_FILES`, not by the current directory, which must stay the user's:
   a path on the command line is relative to it.
8. Signing is opt-in and by name. The identity and the notary credentials stay in the user's keychain or
   certificate store, and the system's own tools read them there.

## Rejected alternatives

- **A flag of `ail build`.** A build makes one file and runs no other compiler; a package does neither.
- **A separate `app.toml` or JSON file.** One more file and one more syntax, for seven values.
- **AppImage on Linux.** It needs a tool this repository does not have, and FUSE on the user's machine, and
  it would still use the system's GTK. A tarball needs only `sh`.
- **An `.msi` or `setup.exe`.** Each needs an outside tool. `Install.cmd` does the same work for one user.
- **A `.dmg`.** A zip is simpler to make and both can be notarized. It can be added.
- **Icon and version resources written into the AIL program by the linker**, and a windowed subsystem flag.
  Useful, and larger; the starting program is still needed to name the hosts.
- **Detecting whether an app uses sound** to leave the sound host out. It is small, and a wrong guess would be
  silence.
- **Taking a password or key file as an option.** It would end up in shell histories and logs.

## Consequences

An older toolchain reports `app` as an unknown manifest line, so a package that has one needs this version.
An unsigned Windows app gets a SmartScreen warning, and an ad hoc signed Mac app has to be allowed in System
Settings the first time.
