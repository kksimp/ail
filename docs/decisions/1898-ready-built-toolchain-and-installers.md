# 1898. Ship ready-built toolchains and two install scripts with each release

- **Status:** Accepted
- **Date:** 2026-12-31
- **Decided by:** AI (delegated, ADR 0076); the designer approved the onboarding plan that asks for them
- **Topic:** release and tooling
- **Spec rules:** none

## Context

A newcomer had to clone the repository and wait about 3 minutes for the first command while the seed built the CLI
([ADR 0855](0855-retire-the-rust-bootstrap.md), [ADR 1208](1208-checkout-ail-is-stage-2.md)). The release assets were bare compiler seeds,
which don't run without the `compiler/`, `std/` and launcher of a checkout.

## Options considered

### Option A — an archive of the tree with the CLI already in `.native/` (chosen)
- **Pros:** the launchers, tools and paths are those of a checkout, so no second way to run AIL exists. The first hello
  world runs in under a second. The builds are reproducible, so one host makes all four.
- **Cons:** 18 to 21 MB a download, most of it sources a user may not read.

### Option B — one binary with the standard library inside
- **Pros:** smaller, one file.
- **Cons:** the compiler reads `compiler/` and `std/` as files and many commands are AIL programs under `tools/`; a large
  change for no gain to the first run.

### Option C — system packages (Homebrew tap, deb, winget)
- **Pros:** familiar.
- **Cons:** each needs its own upkeep. The designer chose to wait for Homebrew's official list instead of a tap.

## Decision

`tools/release/package.sh` makes `ail-vX.Y.Z-{macos-arm64,linux-x64,linux-arm64}.tar.gz`, `ail-vX.Y.Z-windows-x64.zip`
and `SHA256SUMS`, each archive with one folder `ail-vX.Y.Z/`: the committed tree without `tests/`, `corpus/` and the
benchmark tools, the CLI in `.native/`, and `tools/release/RELEASE` (tag and commit), which `ail --version` prints.
`install.sh` and `install.ps1` at the root download one, check its SHA-256, unpack it under the user's own folder
(`~/.ail`, `%LOCALAPPDATA%\Programs\ail`) and add one `bin` folder to PATH. They ask nothing and need no root.

## Rationale

One layout for a checkout and an install keeps every command working with no new code paths. The hash is checked by the
script because `curl` does not; a changed, cut or missing download installs nothing (`tools/release/test-install.sh`,
`test-install.ps1`). The macOS binary is signed with a Developer ID and notarized for people who download in a browser.
The same commit gives the same archive bytes on one host, except the signed macOS one, which carries Apple's timestamp.

## The window host of std.app (2027-01-01)

A first windowed app (`ail new --app demo`, `ail run demo`) failed on a fresh v0.3.1 install: the host was not built.

- macOS: the archive carries the built `AIL App Host.app`, because building it needs Xcode's command line tools. It is
  built, signed and notarized with the rest of the Mac archive, so the released Mac archive is made on a Mac.
- Windows: `install.ps1` builds it, with the C# compiler that is part of Windows.
- std.audio's host goes the same way on macOS and Windows; on macOS it is signed with the audio-input entitlement.
  `package.sh --sign` starts both signed hosts with no window and no sound.
- Linux: not in the archive. The run's error and `ail doctor` give the command with the installed folder in it; the
  script installs gcc and the GTK 3 headers with `apt-get`.

Rejected: a prebuilt Linux host (it would tie the archive to one glibc and needs an ARM64 GTK sysroot to cross-build; it
can be added later) and a prebuilt Windows host in the zip (it needs a Windows machine for every release, and the
installer gets the same result with the system's compiler).
