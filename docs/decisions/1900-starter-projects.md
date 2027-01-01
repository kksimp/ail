# 1900. `ail new` starters for a tool, a web service and a windowed app

- **Status:** Accepted
- **Date:** 2026-12-31
- **Decided by:** AI (delegated, ADR 0076); the three choices and the starter repository are in the onboarding plan the designer approved on 2026-12-31
- **Topic:** 22 — Tools
- **Spec rules:** tool.new.1, tool.new.7 ([22-tools](../spec/22-tools.md)), std.app.10 ([std-app](../spec/std-app.md))

## Context

[ADR 0903](0903-ail-new.md) left templates out until a second shape was wanted. It is now:
a newcomer should have something worth copying after Hello World.

## Decision

- `ail new --tool|--web|--app NAME`. Without a flag, `ail new NAME` is unchanged.
- Each starter is one `main.ail` with a test, plus a `README.md`
  (`compiler/scaffold/templates.ail`).
- `--web` may listen but not connect out. `--app` needs `app,proc`, because
  `std.app` starts a host program.
- A `-` in the name becomes `_` in the `package` line. Before, `ail new hello-ail`
  made a project that `ail run` refused (`mod.pkg.2`).
- `ail run` sets `AIL_APP_HOST`. Before, no project with `caps` could open a
  window: looking for the host outside the project was refused (`eff.allow.3`).
- `tools/starter/` holds the contents of the public `ail-starter` template
  repository: the `--tool` project, a README and a GitHub workflow that downloads a
  released toolchain (ADR 1898), checks its SHA-256 and runs `ail check` and
  `ail test`. The gate checks that it matches what `ail new --tool starter` writes.
- The template is under 0BSD (`tools/starter/LICENSE`), so a copy carries no
  conditions. Decided by the designer, 2026-12-31. Rejected: Apache 2.0 (the copy
  keeps notices) and no licence (no right to reuse).

## Rejected alternatives

- **`--template NAME`.** Longer to type and nothing more to say; there are three kinds.
- **A prompt.** Agents cannot answer it (ADR 0903).
- **No `caps` for `--app`.** Drops deny-by-default (ADR 1195) for the newcomer who
  is least likely to add it back.
- **Make `std.app`'s host start an `app` effect, not `proc`.** A change to the effect
  model for one starter; worth raising if more programs need it.
