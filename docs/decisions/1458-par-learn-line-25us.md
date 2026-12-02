# 1458. A region learned too small for the pool is one under 25 us in order, not 80 us

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for by the designer (make ail-llm's CPU decode fast in pure AIL, 2026-12-01)
- **Topic:** 11 — Concurrency
- **Spec rules:** amends [conc.par.21](../spec/11-concurrency.md)
- **Amends:** [ADR 1317](1317-par-regions-learn-their-cost.md)

## Context

ADR 1317 keeps a region in order while its iterations, at what each took in order, would take
under 80 us. On the M2 the o and qkv products of a decode step of a 1.5B Q4_K_M model learn about
58 and 79 us in order: on the line, so a run flips between the pool and one core, and the whole
token with it (25.9 or 27.4 ms). Four performance cores finish those regions in well under that.

## Decision

The line is 25 us (`PAR_LEARN_NS`). Everything else of conc.par.21 stays.

Measurements (the decode bench `tools/perfbench/micro/decode_q4km.ail`, `act8`, ms a token, two
alternating rounds a setting on the M2):

| Line | qkv | o | token |
|---|---|---|---|
| 80 us | 1.29 / 1.73 | 1.03 / 1.67 | 25.9 / 27.4 |
| 40 us | 1.12 / 1.15 | 0.80 / 0.83 | 25.7 / 26.2 |
| 20 us | 1.13 / 1.12 | 0.80 / 0.80 | 25.9 / 25.6 |
| 0 (always pool) | 1.19 / 1.13 | 0.85 / 0.80 | 27.4 / 25.9 |

On the cloud x86-64 host the same bench gained about 10% at 25 us against 80.

## Rejected alternatives

- **Learning the pooled time too and comparing:** built and measured on the M2; the first
  pooled runs are timed cold, so more regions stayed in order (the 15- and 16-iteration ones)
  and the token lost 3 to 7%.
- **Always the pool (no line):** no better than 20 or 40 us on the M2 and it gives up what
  conc.par.21 saves on hosts where a region costs 50 us or more to start.
- **Keeping 80 us:** the flip costs 0.4 to 1.4 ms a token on the M2.

## Consequences

A region between 25 and 80 us in order now takes the pool; on a host whose start cost is near
60 us such a region gains little and loses at most the difference. Results never depend on it
(conc.par.1). Tests: `par_learn`.
