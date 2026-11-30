# 1403. `std.app` initial window size

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076); number confirmed by the integrator
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.35` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0838](0838-std-app-native-windows.md)

## Context

Every host opened its window at a fixed size (1000 by 720 on Linux and Windows), and an app could not ask for another (kksimp/ail#1752). Visual tests of an app also need a known size.

## Decision

1. `App.size()` returns an optional `WindowSize` (`w`, `h`, points); `frame` sends it as `"size"` on the `view` line.
2. A host reads it from the first `view` line only. The environment variable `AIL_APP_SIZE=WxH` overrides it on every host, so a test fixes the size without touching the app.
3. The Linux host also writes the window to a PNG when `AIL_APP_SHOT=FILE.png` is set and the app has been idle for 400 ms, and exits after the first write when `AIL_APP_SHOT_EXIT=1`. The macOS and Windows hosts do the same with their own capture. These two variables are a testing aid, not protocol.

## Rejected alternatives

- **A resize line from the app at any time.** It fights the user's own resizing; an initial size is what an app needs.
- **Fractional sizes.** Whole points are enough for a window.

## Consequences

An app that sets no size is unchanged. A host that cannot size its window ignores the field.
