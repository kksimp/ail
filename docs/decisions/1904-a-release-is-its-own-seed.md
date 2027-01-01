# 1904. A release is its own seed, and dated seeds live between releases

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** Designer (Kaleb, 2027-01-01: "clean up any seed that doesn't have a dedicated number like 0.2" once the projects have been told to move); that a release is its own seed, and the details, by AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (release tooling; `native.build.3` is unchanged)
- **Amends:** [ADR 1210](1210-seed-mirror-voltare.md), [ADR 1043](1043-versions-tags-changelog.md)

## Context

The mirror held 49 seeds named by date, 4.3 GB, and nobody can tell from `seed-2026.12.31a` which AIL it is. A release's
packages already hold its compiler for each host, built from the tagged commit, which is what a seed is.

## Decision

- **Each release has a seed with the release's name**: `ail/v0.3.1/` on the mirror, the four `ail-seed-*` files built from
  the tagged commit. They also go next to the packages on the GitHub release, as v0.2.0's did, so `fetch-seed` finds them
  there when the mirror is down. They are not the files out of the packages: the packaged macOS binary carries Apple's
  signature and time, so its hash differs.
- **`main` pins the newest release's seed.** `SEED_TAG` then says `v0.3.1`.
- **A dated seed is for between releases only**: when the compiler starts to use a form the last release can't build, or a
  project needs a fix at once. It goes when the next release is out and every project has moved.
- **A commit pins the seed before its own**, so the seed a release's tag names stays for as long as the release does.
  `seed-prune.sh` refuses it, and it refuses a release's own seed.
- `index.json` lists the releases first, newest first, then the dated seeds.

## Consequences

- The tags v0.3.0 and v0.3.1 pin seed-2026.12.31a, v0.2.0 pins seed-2026.11.21a and v0.1.0 seed-2026.11.14b: those dated
  seeds stay. The first release that pins a numbered seed comes after them.

## Rejected alternatives

- **Use the packages as seeds.** One download for both, but the macOS one differs at each signing, so its hash could not
  be checked by building it again ([ADR 0976](0976-public-release-and-seed-trust.md), point 5).
- **A number for every seed.** A version says that the whole gate passed and the changelog is written.
- **Copies of the old pins under the releases' names.** The tags name the old addresses, and a published tag never changes.
