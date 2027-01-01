# 1894. An app chooses its window's background color

- **Status:** Accepted
- **Date:** 2026-12-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.app
- **Spec rules:** std.app.57 ([std-app.md](../spec/std-app.md))

## Context

A dark game flashed white while its window changed size or went in or out of full screen. The hosts take a window's
color from the first `Fill` of the view tree. A canvas under a 3-D view has none, and can have none: its ops are drawn
over the picture, so a fill would hide it. What showed instead:

| Host | Where | Color |
|---|---|---|
| Linux | the canvas, and the child window the program's GPU draws, until its first picture | the theme's, white |
| Linux | room the window gained while the host was busy | black |
| Windows | the canvas | `#f3f3f3` |
| Windows | room the GPU's child window gained | the brush of its window class, white |
| macOS | the canvas, and the layer of a 3-D view without a picture | the system's |

The Linux rows were measured on a virtual screen. The rest is from the code and from a game's report.

## Decision

`App.background(self) int?`, `none` by default, sent as `"background"` in the `view` line. The host shows it wherever
nothing is drawn. It is an `int` `0xRRGGBB` like every other color of `std.app`.

It goes before the first `Fill` for the window's own color and for whether the controls are light or dark, since the app
said it. A canvas with a `Fill` keeps that as its own background.

The hosts give the color to the window system too, not only to their own drawing: the background of the X11 windows on
Linux, the brush of the window classes on Windows, the window and the layer on macOS. Each of those fills new room
before the program that owns it has run.

## Rejected alternatives

- **A `Fill` of no size as the first op.** It works on Windows today by accident. Nobody would find it, and it leaves
  the window system's own fill as it is.
- **The background of the 3-D scene.** The host cannot know it, it changes with the time of day, and an app without a
  3-D view has the same flash.
- **Black under every 3-D view.** An app that sets nothing keeps its look, and a light app would flash black.
- **A line of its own, sent through `lines()`.** The window opens with the first `view` line, so the color would come
  after the first white frame.
- **A field of `WindowSize`.** That is read once, and a color may follow the app's theme.
- **A color with alpha.** A window one can see through is another feature, and none of the three hosts has it.
