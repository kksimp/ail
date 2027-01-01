# AIL

**AI-First Language**, by Voltare. Pronounced "ale".

AIL is a native, memory-safe systems language for AI agents **and** people. It compiles straight to
machine code for Linux, macOS and Windows, with a garbage collector and no lifetimes to annotate.

```ail
enum Order
    Buy(item str, count int)
    Refund(item str)

fn parse_order(line str) Order ! str
    words := line.split(" ")
    match words[0]
        "buy" =>
            count := words[2].to_int() else return "bad count in: {line}"
            Order.Buy(words[1], count)
        "refund" => Order.Refund(words[1])
        _ => return "unknown order: {line}"

fn main()
    mut stock := Map[str, int]()
    stock["tea"] = 5
    for line in ["buy tea 2", "refund tea", "steal tea", "buy tea lots"]
        order := parse_order(line) else err
            print("skipped, {err}")
            continue
        match order
            Order.Buy(item, count) => stock[item] -= count
            Order.Refund(item) => stock[item] += 1
    print("tea left: {stock["tea"]}")
```

```
skipped, unknown order: steal tea
skipped, bad count in: buy tea lots
tea left: 4
```

## Try it

Install the ready-built release on macOS (Apple silicon) or Linux:

```sh
curl -fsSL https://raw.githubusercontent.com/kksimp/ail/main/install.sh | sh
```

On Windows, in PowerShell:

```powershell
irm https://raw.githubusercontent.com/kksimp/ail/main/install.ps1 | iex
```

v0.3.0 on Windows: use the built-in Windows PowerShell, not PowerShell 7, where `ail run` fails, and name the
folder in `ail test .`. The next version repairs both ([known limits](CHANGELOG.md)).

Then `ail new hello` makes a project with a test, and `ail run hello` runs it. `ail new --tool`, `--web`
and `--app` start from a working program.

To build AIL from source instead (on Windows, use `.\ail.ps1` in place of `./ail`):

```sh
git clone --depth 1 https://github.com/kksimp/ail
cd ail
./ail run examples/hello.ail
cd ..
ail/ail new hello              # your own project, with a test
ail/ail run hello
```

The first run takes a few minutes: it downloads a small seed compiler, checks its hash and builds
`ail` from source. Later runs start at once. Next: the [tutorial](docs/tutorial.md) and the
[examples](examples/README.md).

## Why AIL

- **Native and safe.** Values are independent copies, safe code has no data races, and the compiler
  and its back end are written in AIL, with no LLVM.
- **Errors you can act on.** Each diagnostic names a language rule that `ail explain` describes, and
  the certain fixes are applied for you.
- **Built for agents too.** `ail context`, `ail ask` and `ail mcp` answer questions about your code, and
  `ail new` writes the instructions an agent needs.
- **One tool.** `ail build`, `run`, `test`, `fmt` and `check`.

## What to expect

**Status:** Stage 2, native self-hosting. The Rust bootstrap is deleted
([ADR 0904](docs/decisions/0904-rust-bootstrap-deleted.md)); `ail` builds itself.
See [docs/status.md](docs/status.md). Current release: v0.3.1
([changelog](CHANGELOG.md)).

AIL is pre-1.0: the language and std still change, and spec
rule IDs are stable while the behaviour behind them may not be. The compiler,
the std and the tools are written in AIL by AI agents under the direction of a
human designer, who makes the serious design calls; every test gate runs
on the designer's own machines (there is no hosted CI). What is implemented is listed,
with its tests, in [docs/status.md](docs/status.md); experimental or not yet
built: Windows ARM64, GPU compute (`std.gfx`) and NPUs. `std.audio` decodes FLAC and
Opus but is young and not gated on every host. The TLS and
cryptography are AIL's own and have had **no third-party audit**
([SECURITY.md](SECURITY.md)).

Models have seen little AIL, so an AI agent needs more tries to reach working code in AIL than
in C today. How much more, what the compiler's diagnostics recover, and where the measured
runs fell short of the target are in [docs/agent-benchmark.md](docs/agent-benchmark.md).

## Targets

Linux, Windows, and macOS are all first-class.

| | x86-64 (v3) | ARM64 (v8.2-A) |
|---|---|---|
| Linux | ✓ | ✓² |
| Windows | ✓ | experimental¹ |
| macOS | — | ✓ |

¹ The compiler emits Windows ARM64 executables, but they have not been run on
Windows ARM64 hardware and there is no seed for that host
([ADR 0968](docs/decisions/0968-aarch64-windows-target.md)).

² Linux ARM64 is tested under `qemu-aarch64` user emulation, not on hardware.

All targets are 64-bit and little-endian. x86-64 and ARM64 are developed in
strict lockstep ([ADR 0008](docs/decisions/0008-isa-priority-policy.md)). For
now, testing is local: the gate runs on macOS and Linux
([ADR 0842](docs/decisions/0842-mac-first-gate.md)), and the same suites must
pass on Windows x86-64 before every release
([ADR 0925](docs/decisions/0925-windows-release-gate.md)).

## Install

The one-line install in [Try it](#try-it) downloads the ready-built release, checks its SHA-256, unpacks
it under `~/.ail` (`%LOCALAPPDATA%\Programs\ail` on Windows) and adds its `bin` to your PATH. It needs no
compiler build and no root or administrator. To remove AIL, delete that folder, the build cache and the
PATH entry; [install.sh](install.sh) and [install.ps1](install.ps1) list them and their settings.

### From a source checkout

To work on AIL or run the newest `main`, clone the repository (a shallow clone is much smaller) and run
`./ail` from its root, or `.\ail.ps1` in PowerShell 5.1 or later. Seeds are published for macOS ARM64,
Linux x86-64, Linux ARM64 and Windows x86-64. Windows notes (PowerShell 5.1 and 7, execution policy,
where files go): [docs/windows.md](docs/windows.md).

To run the checkout's `ail` from anywhere, put it on your PATH, so a project's agent kit and MCP
registration can run a bare `ail` ([ADR 1058](docs/decisions/1058-ail-on-path-and-doctor.md)).
`ail doctor` checks the toolchain and `ail doctor --path` prints the line to add to your shell profile.

```sh
mkdir -p ~/.local/bin && ln -s "$PWD/ail" ~/.local/bin/ail   # a symlink works: ail finds its root through it
ail doctor --path                                            # the PATH line for your profile, if ~/.local/bin is not on it
ail help                                                     # every command; `ail help CMD` for one
```

On Windows, add the clone's directory to `PATH` (`ail doctor --path` prints the PowerShell line) and use `ail.cmd`.

What the first run does:

1. Downloads the **seed** for your host (a native `ail` binary for macOS ARM64,
   Linux x86-64 and ARM64, Windows x86-64) with `curl`, or `Invoke-WebRequest`
   on Windows. It tries `https://seeds.voltare.us/ail/<tag>/` first and falls
   back to the GitHub release of the same tag. No account is needed.
2. Checks its SHA-256 against `tools/release/seeds.sha256` and refuses it on a
   mismatch, whichever source it came from. A copy that fails the check is
   discarded and the next source is tried. Who builds seeds and how to check one yourself:
   [ADR 0976](docs/decisions/0976-public-release-and-seed-trust.md).
3. Builds the current compiler from source with the seed, into `.native/`.
   Later runs rebuild only when `compiler/` or `std/` changes.

In a checkout, `./ail` then rebuilds the compiler with itself, so `ail build` and `ail run` use the tree's own stage 2 compiler, not the seed's. `AIL_USE_SEED=1 ./ail ...` keeps the seed-built stage 1 ([ADR 1208](docs/decisions/1208-checkout-ail-is-stage-2.md)).

`ail run` keeps built programs in a cache (`AIL_CACHE_DIR`, else
`$XDG_CACHE_HOME/ail/build`, `~/.cache/ail/build`, or
`%LOCALAPPDATA%\ail\build` on Windows), up to 1 GiB; delete it at any time. Nothing else
outside the repository is written. Needs: `bash`, `curl`, `git`, and
`shasum` or `sha256sum` (macOS and Linux have them); no C compiler, no
Python, no package manager. To remove AIL, delete the clone and the cache.

## Documentation

Documents are written for AI agents and people, in the usual order:

1. **Getting started:** [Install](#install), [AIL on Windows](docs/windows.md), [tutorial](docs/tutorial.md)
2. **Tour:** [How-to](docs/how-to.md), [quick reference](docs/quick-reference.md)
3. **Language reference:** [specification](docs/spec/README.md), [glossary](docs/glossary.md)
4. **Standard library:** the module notes in [std-modules.md](docs/std-modules.md); `ail card std.MODULE` lists a module's functions, `ail ask std WORDS` finds one; rules in [spec chapter 17](docs/spec/17-std.md)
5. **Tooling:** [packages](docs/packages.md), [benchmarks](docs/benchmarks.md), [native build guide](docs/design/native-guide.md)
6. **For agents:** [agent benchmark](docs/agent-benchmark.md) (measured results), [For agents](docs/for-agents.md) (the loop, `ail check` output and exit codes, canonical patterns, the mistakes that cost the most), [language card](docs/language-card.md) (core card: `ail card`; everything in one file: [llms-full.txt](llms-full.txt))

Also: [documentation index](docs/README.md), [vision](docs/vision.md), [design decisions](docs/decisions/README.md), [open questions](docs/open-questions.md), [roadmap](docs/roadmap.md).

AI agents: start with [For agents](docs/for-agents.md), then [llms.txt](llms.txt) for the list of docs to load. To work on AIL itself, read [AGENTS.md](AGENTS.md).

### Agent kit for your project

`ail new NAME` writes an `AGENTS.md` and a `.mcp.json` into the new project (`--no-agent` skips them). In an existing project, run `ail new .`: it writes the same two files and never overwrites one (if `AGENTS.md` exists it prints the block to add). The kit is this, and nothing else (at most 475 tokens, [tool.new.3](docs/spec/22-tools.md)):

```
# AGENTS.md

AIL project: source is `.ail`, the CLI is `ail`. Use a tool when its line applies, not as a ritual.

- Read `ail card full` once, all of it (about 16,000 tokens; bare `ail card` is only the core), before writing code. It names the spellings agents guess wrong (Habits from other languages) and the code that compiles but does not do what you meant ("Compiles, but is not what you meant"); few diagnostics reach the second, so check it yourself.
- `ail check`, `build`, `run` and `test` rewrite some wrong spellings in your files and print `fixed ...`. Read the file again before you edit it.
- Then look up, never guess: `ail card TOPIC`, `ail ask std WORDS` (std and methods), `ail ask how WORDS`.
- A diagnostic `error[RULE]`: `ail check --fix FILE` applies the fixes it carries; `ail explain RULE` gives the meaning and a fix.
- Before editing a function you did not write: `ail context FILE FN --budget 800` (callees, callers, types, tests), not the whole file.
- Before changing a signature or a type: `ail ask FILE what calls FN` (also: who uses T). Never grep.
- Two candidate fixes: `ail try FILE` checks and tests each on a copy.
- A change across several functions in a program with `@test` functions: `ail task start FILE GOAL`, `ail task verify` (check, tests, what no test covers), `ail task finish` (writes `.ail/cert.json`).
- `ail task verify` runs only the check and the `@test` functions: run the project's own build and test commands as well.
- `ail fmt FILE` formats; `ail test FILE` runs the `@test` functions.
- `.mcp.json` registers `ail mcp`: the same tools as MCP calls (`ail_ask`, `ail_check`, `ail_context`, `task_start`, ...), kept warm between calls.
```

`.mcp.json` registers `ail mcp` on stdio, so the same tools are MCP calls.

## Built with AIL

First-party apps, each in its own repository (AGPL-3.0), written in AIL and pinned to an ail commit:

- [garlic](https://github.com/kksimp/garlic): a web browser
- [garlic-press](https://github.com/kksimp/garlic-press): a PDF viewer
- [ail-edit](https://github.com/kksimp/ail-edit): a code editor
- [clove](https://github.com/kksimp/clove): a compressor
- [Husk](https://github.com/kksimp/Husk): a disk analyzer for macOS
- [ail-kernel](https://github.com/kksimp/ail-kernel): a kernel proof of concept

## Contributing and security

- [CONTRIBUTING.md](CONTRIBUTING.md): how a change gets tested without hosted CI, and what a PR needs.
- [SECURITY.md](SECURITY.md): report vulnerabilities as GitHub issues with the Security report template (public while the project is small).

## License

Apache License 2.0 with a Runtime Library Exception. See [LICENSE](LICENSE):
the toolchain, its sources and docs are Apache-2.0; code the toolchain
embeds into the programs you compile carries no attribution requirement
(ADR 0510).
