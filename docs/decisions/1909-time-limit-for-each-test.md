# 1909. `--timeout` sets the time limit for each test

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** testing
- **Spec rules:** test.time.1 ([19-testing](../spec/19-testing.md))

## Context

`ail test` killed every test after a fixed 30 s. `--timeout` was accepted and
could only shorten a test, so a heavy test failed on a slow or busy machine
with no way to allow it more (kksimp/ail#3413).

## Decision

The existing `--timeout MS` is the limit of each test; without it the limit
stays 30 s, and the message says how to change it.

## Rejected alternatives

- An attribute on the test: new language surface for what a flag already says,
  and the right figure depends on the machine.
