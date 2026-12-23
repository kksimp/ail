# 1700. A slow view does not fall behind its events

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** the app toolkit
- **Spec rules:** std.app.54

## Context

`run` handled one event, built the whole view and wrote it out before it read the
next. Scroll and pointer events come faster than a large view can be built, so
they queued and the window lagged: 200 scrolls drew 200 views (kksimp/ail#3018).

## Decision

1. While events wait, `update` runs for them first. The view is built when none
   wait, before a `close`, and at least every 16 ms.
2. A run of waiting `move` events, or of `scroll` events, with the same canvas,
   button and modifiers is one event; scroll distances add up.
   `App.every_move` (default `false`) turns the joining of `move` events off.
3. The new view is compared with the last one as values before it is written as JSON.

Everything else an `update` asks for is still sent after each event, so no
`lines()` request is lost. No app has to change.

## Consequences

- An app that keeps up sees no difference.
- An app that draws along the pointer's path says `every_move` to keep every point;
  without it, it gets fewer points when it falls behind.
- One copy of the last view tree is kept between events.

## Rejected alternatives

- Joining only when an app asks: a slow view would stay slow for every app that
  has not asked.
- Joining events in the three hosts: three implementations, and a host cannot
  tell that the app is behind.
- Building the view only when the queue is empty: a flood of events would freeze
  the window.
