# Standard library: `std.gfx` real-time frame loop

Chapter key: `std`

> **Status:** Drafted. The headless half (ADR 0956) and the CPU-drawn window
> loop on the macOS host (ADR 0957) are implemented; the GPU parts are planned
> (ADR 0958) and have no rule IDs until they ship. The 2-D
> game drawing of std.gfx.12-16 is CPU-drawn (ADR 1689). Design: [gpu-frame-loop.md](../design/gpu-frame-loop.md).

**std.gfx.1** — `use std.gfx` imports `trait Game`, `Input`, `Frame`, `Cmd`,
`Stats` and the functions below. `trait Game` has `update(mut self, input
Input, dt float)` and `draw(self, mut f Frame)`. `Frame` is an ordered list
of draw commands (`Cmd`: `Clear`, `Rect`, `Line`, `Text`, and those of
`std.gfx.12`-`std.gfx.14`), built with
`new_frame`, `clear`, `rect`, `line` and `text`. *(ADR 0956)*

**std.gfx.2** — `Input` is a value: `down` (every key held), `pressed` and
`released` (keys that changed since the previous frame), `text` typed, the
pointer (`x`, `y`), the mouse buttons held (`buttons`: left 1, right 2, any
other 4) and those pressed since the previous frame (`clicked`, the same bits,
so a quick tap is not missed), and `wheel`. `down(i, key)`, `pressed(i, key)`
and `released(i, key)` ask about one key; `idle()` is an input with nothing
held. A key is a `ui.KeyCode` (`std.ui.7`): `gfx.down(i, Right)`,
`gfx.pressed(i, Text("a"))`. Pure data, so tests build it by hand.
*(ADR 0956, ADR 1068)*

**std.gfx.3** — `next_input(prev, events)` makes the next frame's `Input`
from the previous one and the `std.app` events since: `key` presses a key
(its auto-repeats do not press again), `keyup` releases it (`key_up(key)`
makes that event for a `ui.KeyCode`) under the name it was pressed with, also
when Shift changed in between (Shift+W held, then `w` let go, releases `W`), `click`, `down`, `up` and `move` set the pointer, `down` holds a
mouse button until its `up`, `click` and `down` set `clicked`, `scroll` adds to the
wheel. *(ADR 0956)*

**std.gfx.4** — `script(mut g T, w, h, dt, steps)` runs `update` and `draw`
for each step of events with no window, `dt` seconds apart, and returns
`dump(frame)` after each; `dump` is one line per command after a header
`frame WxH cmds=N`, and `cmd_text(c)` is one command's line. It has no
effects. *(ADR 0956)*

**std.gfx.5** — `stats(f)` gives `cmds`, `fills` (`Clear`, `Rect`, `Polygon`,
`Circle` and `Sprite`),
`lines` and `texts` of a frame. *(ADR 0956)*

**std.gfx.6** — `use std.gfx.host` adds `run(mut g T, title str, w int, h int)
! GfxError` for any `T` that implements `Game`. It starts the app host
(`std.app.10`), shows a window with one canvas, and once per display refresh
runs `next_input`, `update` (with `dt` the seconds since the last shown frame,
at most 0.1), `draw`, and presents, until the window closes. The window is sized so that its canvas is exactly `w` by `h` points, one point per surface pixel (a Retina display shows each pixel on a 2 by 2 square). It has the effects
of `app.run`. A host that can't map the surface, or a missing host, fails with
`GfxError`. *(ADR 0957)*

**std.gfx.7** — The frame is drawn by the CPU into the back one of two RGBA8
buffers (`Clear`, `Rect` and `Line` in pixels; `Text` is drawn as std.gfx.13 says; only when no font is set and no system font is found does `run` send the line `{"v":1,"t":"text","id":"gfx","items":[{"x","y","s","size","color"}]}` when the frame's text changes, and the host draws it over the surface, where `pixels` shows none; anything
off the surface is dropped). The host shows a buffer as the whole canvas,
scaled. *(ADR 0957)*

**std.gfx.8** — The buffers live in one shared mapping that starts with `O` unused bytes (and ends with as many), so that no buffer begins at a page boundary where the runtime's block check would see the end of another block. The program makes a
file with `mkstemp` under `$TMPDIR` (mode 0600, random name), maps it
`MAP_SHARED`, and sends `{"v":1,"t":"surface","id":"gfx","w":W,"h":H,
"stride":S,"offset":O,"count":2,"path":P}` through `lines` (`std.app.21`); per frame it
sends `{"v":1,"t":"present","id":"gfx","buf":K}`. The host maps the file by
path, shows buffer K at its next draw, and answers each drawn frame with the
event `vsync` (`id`, `dx` the seconds since the previous one). The program
unlinks the file at the first `vsync`. A host skips a `surface` it can't map.
On Windows, which has no `mkstemp` or `MAP_SHARED` file, the program makes a
named, pagefile-backed file mapping (`CreateFileMappingA` with name
`Local\ail-gfx-PID-TICK`, `MapViewOfFile`) with the same layout, sends the
name as `"name":N` in the `surface` line in place of `"path"`, and keeps the
mapping for the life of the process; the host opens it with
`OpenFileMappingA`, and nothing is unlinked. The host sends `vsync` once the
drawn frame has reached the compositor (`DwmFlush`). *(ADR 0957, ADR 1044)*

**std.gfx.9** — `host.pixels(f Frame) List[int] ! GfxError` draws `f` the way
`run` does into a fresh surface and returns its pixels as `0xRRGGBB`, row by
row (`w * h` numbers), with no window: a test sees what would be shown. Alpha
is ignored.

**std.gfx.10** — `use std.gfx.watch` adds `run`, as `host.run` with the attach
listener on (`attach.wire.1`), for a game that implements `attach.Observe`.
`ail attach screen` then answers with the last frame's commands: `Clear` and
`Rect` as boxes, `Line` as lines, `Text` as text (`std.app.24`). `ail attach
observe` gives the game's observed values and `gfx.cmds`, `gfx.fills`,
`gfx.lines` and `gfx.texts` of the last frame. *(ADR 0979)*

**std.gfx.11** — `Input.pads` holds the connected gamepads (`pad(i, n)` is
gamepad `n`, or `no_pad()`). A `Pad` has `buttons`, `pressed` and `released`
(bit sets of `pad_bit(button)` for a `PadButton`: `A` 1, `B` 2, `X` 4, `Y` 8,
`Lb` 16, `Rb` 32, `Back` 64, `Start` 128, `L3` 256, `R3` 512, `Up` 1024,
`Down` 2048, `Left` 4096, `Right` 8192; ADR 1068), sticks `lx`, `ly`, `rx`, `ry` from -1.0 to 1.0 (right and
up are positive) and triggers `lt`, `rt` from 0.0 to 1.0. `pressed` and
`released` hold every button that went down or up since the previous frame,
also over several events of one frame: a tap sets both. `pad_down`,
`pad_pressed` and `pad_released` ask about one button. The host sends the
event `pad` (`id` the gamepad's number, `text` the state `buttons,lx,ly,rx,ry,
lt,rt`, empty when disconnected) when a gamepad's state changes, and
`pad_event(n, state)` makes one for a test. The macOS host reads gamepads with
GameController, the Linux host with evdev and the Windows host with XInput and, for PlayStation
pads, raw input (polled with each drawn frame, connected pads numbered from 0:
XInput's in slot order, then the PlayStation pads); a host that can't sends no
`pad` event, so `Input.pads` stays empty and every pad reads as `no_pad()`: a game
must not need a gamepad. *(ADR 0985, ADR 1929)*

**std.gfx.17** — `Pad.kind` is a `PadKind`: `Xbox`, `PlayStation`, `Nintendo`
or `Other`, which is also what a pad is where the host cannot tell. The host
says it before a pad's first state, with a `pad` event whose `text` is
`kind,NAME` (`xbox`, `playstation`, `nintendo` or `other`); a program that
reads states itself skips it. The macOS host asks GameController, the Linux
host goes by the device's vendor, and the Windows host says `Xbox` for a pad of
XInput and `PlayStation` for one it reads with raw input, which does not yet
rumble there. `gfx.rumble(f, n, low, high, ms)` shakes gamepad `n` once
the frame `f` is drawn: `low` is the strength of the heavy motor and `high` of
the light one, each held to 0.0 to 1.0. It ends by itself after `ms`
milliseconds, a later one for the same pad takes its place, and `ms` 0 stops
it. The frame's `rumbles` holds what was asked for. Where the pad or the host
cannot, nothing happens. *(ADR 1911)*

**std.gfx.18** — `gfx.Game` has `hold_pointer(self) bool` (default `false`); while
it is `true` the window holds and hides the pointer as std.app.58 says. `Input.dx`
and `Input.dy` are how far the held pointer moved since the previous frame, in
points, and 0.0 when it is not held. *(ADR 1923)*

**std.gfx.12** — `polygon(f, points, color)` fills the polygon through `points`
(`x0, y0, x1, y1, ...`) by non-zero winding; fewer than 3 points draw nothing.
`circle(f, x, y, r, color)` fills a disc. `sprite(f, img, x, y, w, h)` draws a
`std.image.Image` scaled into the rectangle, taking the nearest source pixel
and blending by its alpha; the pixels are not copied into the frame. `Rect`
and `Sprite` cover the pixels whose centre is inside. `Polygon`, `Circle` and
`Line` edges are smoothed: a pixel on an edge is blended by the part of it
covered (another drawing path may differ slightly in those pixels). A line is
one pixel wide between its ends' pixel centres. Two shapes that share an edge
can let a little of what is under them show along it; a `line` on the border
hides it. *(ADR 1689)*

**std.gfx.13** — `alpha(f, a)` sets the opacity, 0.0 to 1.0, of the shapes and
lines after it (source over; `Clear` ignores it). `clip(f, x, y, w, h)` limits
the commands after it, `Clear` included, to the rectangle until `unclip(f)` or
another `clip`; clips do not nest. `Text` is drawn where it stands in the
list, so later shapes cover it, with its top left at (`x`, `y`); alpha and the
clip apply to it. `use_font(f, face)` sets the `std.font` font of the text
after it; without one the system's monospace font is used, read from a fixed list of
system files that a program's `fs` scopes do not cover. *(ADR 1689)*

**std.gfx.14** — `camera(f, c)` draws the commands after it through `Camera(x,
y, scale)`: the world point (`x`, `y`) is at the frame's top left and one unit
is `scale` pixels (`scale > 0`). It moves and scales shapes, sprites, clips,
line ends and text, not a line's one-pixel width; `Clear` is not affected.
`to_screen(c, x, y)` and `to_world(c, x, y)` convert a point either way.
*(ADR 1689)*

**std.gfx.15** — `inside(points, x, y) bool` says whether the point is inside
the polygon by the rule `polygon` fills it with, in the coordinates of
`points`. *(ADR 1689)*

**std.gfx.16** — `std.gfx.host.draw_ns(f, times) int ! GfxError` draws `f`
`times` times into a surface with no window and returns the mean nanoseconds of
one draw. *(ADR 1689)*

## Examples

```ail rules=std.gfx.12,std.gfx.13,std.gfx.14,std.gfx.15,std.gfx.16
use std.gfx
use std.gfx.host

fn main()
    cam := gfx.Camera(x: 0.0, y: 0.0, scale: 2.0)
    state := [1.0, 1.0, 9.0, 1.0, 5.0, 8.0]
    mut f := gfx.new_frame(32, 24)
    gfx.clip(mut f, 0.0, 0.0, 24.0, 24.0)
    gfx.camera(mut f, cam)
    gfx.polygon(mut f, state, 0x307050)
    gfx.alpha(mut f, 0.5)
    gfx.circle(mut f, 5.0, 4.0, 2.0, 0xffffff)
    gfx.unclip(mut f)
    print(gfx.stats(f).fills)
    x, y := gfx.to_world(cam, 10.0, 8.0)
    print(gfx.inside(state, x, y))
    ns := host.draw_ns(f, 1) else err
        print(err.why)
        return
    print(ns >= 0)
```

```ail rules=std.gfx.11
use std.gfx

fn main()
    i := gfx.next_input(gfx.idle(), [gfx.pad_event(0, "1,0.5,-0.5,0,0,0,1.0")])
    print(gfx.pad_down(i, 0, A))
    print(gfx.pad(i, 0).lx)
    print(gfx.pad(i, 3).buttons == gfx.no_pad().buttons)
```

```ail rules=std.gfx.1,std.gfx.2,std.gfx.3,std.gfx.4,std.gfx.5
use std.app
use std.gfx

struct Dot
    x float

impl gfx.Game for Dot
    fn update(mut self, input gfx.Input, dt float)
        if gfx.down(input, Right)
            x += 10.0 * dt

    fn draw(self, mut f gfx.Frame)
        gfx.clear(mut f, 0)
        gfx.rect(mut f, self.x, 0.0, 2.0, 2.0, 0xff0000)

fn main()
    mut d := Dot(x: 0.0)
    steps := [[app.key("right")], [gfx.key_up(Right)]]
    frames := gfx.script(mut d, 16, 8, 1.0, steps)
    print(frames[1])
    i := gfx.next_input(gfx.idle(), [app.key("a")])
    print(gfx.pressed(i, Text("a")))
    f := gfx.new_frame(4, 4)
    print(gfx.stats(f).cmds)
```

```ail norun rules=std.gfx.6,std.gfx.7,std.gfx.8
use std.gfx
use std.gfx.host

struct Ball
    x float
    v float

impl gfx.Game for Ball
    fn update(mut self, input gfx.Input, dt float)
        x += v * dt
        if x > 300.0 or x < 0.0
            v = 0.0 - v

    fn draw(self, mut f gfx.Frame)
        gfx.clear(mut f, 0x000000)
        gfx.rect(mut f, x, 100.0, 20.0, 20.0, 0xff8800)

fn main()
    mut b := Ball(x: 10.0, v: 120.0)
    host.run(mut b, "ball", 320, 240) else err
        print("{err.why}")
```

```ail rules=std.gfx.7,std.gfx.9
use std.gfx
use std.gfx.host

fn main()
    mut f := gfx.new_frame(4, 3)
    gfx.clear(mut f, 0x112233)
    gfx.rect(mut f, 1.0, 1.0, 2.0, 1.0, 0xff0000)
    gfx.line(mut f, 0.0, 0.0, 3.0, 0.0, 0x00ff00)
    px := host.pixels(f) else err
        print(err.why)
        return
    print(px.len())
    print(px[0])
    print(px[5])
    print(px[11])
```

```ail rules=std.gfx.10,std.app.24
use std.attach
use std.gfx
use std.gfx.host

struct Dot
    n int

impl gfx.Game for Dot
    fn update(mut self, input gfx.Input, dt float)
        n += 1

    fn draw(self, mut f gfx.Frame)
        gfx.rect(mut f, 1.0, 1.0, 2.0, 2.0, 0xff0000)

impl attach.Observe for Dot
    fn observed(self) List[attach.Observed]
        [attach.observed("n", "int", "{n}")]

fn main()
    mut l := host.new_loop(Dot(n: 0), "dot", 8, 8)
    _ := host.advance(mut l, 0.1)
    mut tr := attach.Tracker.new()
    tr.update(l.observed())
    print(tr.observe(["gfx.cmds"], 0))
```

```ail rules=std.gfx.7
use std.gfx
use std.gfx.host

fn main()
    mut f := gfx.new_frame(40, 20)
    gfx.text(mut f, 2.0, 3.0, "hi", 12.0, 0xff0000)
    print(host.text_line(f))
    print(host.text_line(gfx.new_frame(4, 4)))
```
