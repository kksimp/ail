# 1513. CRLF checkouts: `ail fmt` keeps a file's line endings, golden comparisons read CRLF as LF

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** Tools; testing
- **Spec rules:** [tool.fmt.1](../spec/22-tools.md), [test.golden.3](../spec/19-testing.md) (amended)
- **Amends:** [ADR 1229](1229-test-golden-and-temp-fixtures.md)

## Context

Git for Windows checks text files out with CRLF line endings when `core.autocrlf=true`, its default. In such a
checkout `ail fmt --check` reported every correct file as changed, and `test.golden` and the `.out` snapshots of
`ail test` failed, because each compared bytes against LF text (kksimp/ail#2249, found building Allium on Windows).
This repository already pins LF in `.gitattributes`; user projects have no such line.

## Decision

- `ail fmt` keeps the line ending the file uses: when the first line ends in CRLF, the canonical text is compared and
  written with CRLF on every line. `--stdout` prints LF. A `--check` diff compares the texts with CRLF read as LF, and
  a file whose only difference is mixed endings gets a one-line note.
- `test.golden` and the `.out` comparison of `ail test`'s snapshot update read the file's CRLF as LF, unless the
  program's own text holds a carriage return; then the bytes are compared as before.

## Options considered

- **Normalize on read and also pin LF in `.gitattributes`.** Chosen: the pin keeps this repository's goldens stable
  (it was already there), and the tools work in user projects with default Git settings.
- **Pin LF only.** Rejected: fixes this repository and no user project.
- **`ail fmt` always writes LF.** Rejected: Git then reports every formatted file as modified in a CRLF checkout.
- **Golden comparisons that ignore line endings always.** Rejected: a test of CRLF output (HTTP, SMTP) would pass
  with LF output. Reading CRLF as LF only when the output has no carriage return keeps those tests exact.

## Consequences

- A golden file stored with CRLF still fails a test whose output is LF with a lone `\r` somewhere; that is a real
  difference.
- Other tools that compare bytes (the gate's own goldens) are unchanged; the repository pin covers them.
