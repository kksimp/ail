# Standard library: attach and `@observe`

Chapter key: `attach`

> **Status:** Drafted (ADR 0884, amending ADR 0879; ADR 0986 adds `@tool`). The field attribute, its
> check, the protocol functions, the listener and the app wrapper are built;
> the `Observe` generator is built; the `ail run` default and `ail build --attach`
> (a source shim, `attach.run.1-3`) are built; `@tool` methods, `tools`, `call`
> and `ail attach mcp` (`attach.tool.1-5`) are built.

A running program tells an attached agent its state directly, read-only.

**attach.observe.1** — An `@observe` field has type `int`, `float`, `bool` or
`str`, a payload-less enum, or a `List` of those. Anything else cannot be read
as text. *(ADR 0884)*

**attach.observe.2** — An `@observe` field of any other type is a compile-time
error whose `help` lists the allowed types. *(ADR 0884)*

```ail error=attach.observe.2 rules=attach.observe.2
struct Cart
    @observe total int?
    name str

fn main()
    c := Cart(total: none, name: "tea")
    print(c.name)
```

```ail rules=attach.observe.1
enum Mode
    On
    Off

struct Panel
    @observe count int
    @observe tags List[str]
    @observe mode Mode

fn main()
    p := Panel(count: 1, tags: ["a"], mode: Mode.On)
    print(p.count)
```

**attach.observe.4** — `attach.Observe` is the trait of types that report
their observed values: `observed(self) List[Observed]`, whose default reports
none. An `impl attach.Observe for T` with no methods gets `observed` from a
built-in generator (as `ToJson` does, ADR 0850): one `Observed` per `@observe`
field, in order, with the field's name, its type as written and its value as
JSON text (numbers and bools as written, a `str` quoted, a payload-less enum
as its variant name in quotes, a `List` as a JSON array). A type may write the
`impl` by hand instead. Without such an `impl`, nothing is generated. *(ADR 0884)*

## The protocol

`use std.attach` provides the protocol as pure functions: `Observed`,
`Tracker`, `answer`, `authorized`. The listener that carries it is separate.

**attach.wire.2** — A request line without the token the program published, or
with another one, is answered with an error and does nothing. *(ADR 0884)*

**attach.wire.3** — A request is one JSON object on a line and a reply is one
JSON object on a line, with `"v":1`. A line that is not JSON gets an error
reply. *(ADR 0884)*

**attach.wire.4** — The queries are `observe`, `screen`, `heap` and `tools`, and
`input` and `call` (`attach.input.1`, `attach.tool.4`). Any other `q` gets an error reply that says the queries are
those and that all but `input` and `call` only read. `screen` answers with the `std.screen` query
named by `x`, `y`, `w`, `h`, `role`, `color`, `text` and `budget`. `heap` gives
the summary the program supplies, or an error when it has none. `input`
(`attach.input.1-3`) and `call` (`attach.tool.4`) are the requests that act; the
others, `tools` among them, only read. *(ADR 0884, ADR 0919, ADR 0986)*

**attach.wire.5** — `observe` answers `{"v":1,"rev":N,"values":{name:value}}`.
`names` limits the values; `since` limits them to those that changed after
revision `since`. A `Tracker` raises its revision once per `update` that adds
a value or changes one. *(ADR 0884)*

```ail rules=attach.wire.2,attach.wire.3,attach.wire.4,attach.wire.5
use std.attach
use std.screen

fn main()
    mut tr := attach.Tracker.new()
    tr.update([attach.observed("total", "int", "3")])
    s := screen.Screen(w: 10.0, h: 10.0, items: [])
    print(attach.answer("\{\"q\":\"observe\",\"token\":\"k\"}", "k", tr, s, ""))
    print(attach.answer("\{\"q\":\"observe\"}", "k", tr, s, ""))
```

**attach.wire.8** — `attach.screen_reply(req, sc)` is the reply to a `screen`
request `req` (already parsed) over the screen `sc`: `{"v":1,"text":T}`, where `T`
is the answer of `std.screen` as text, cut to the number `budget` names (`0` or
none for no cut). With `x` and `y` it is `what_is_at`, and with `w` as well (and `h`,
default 1) `describe`; otherwise it is `find` with `role`, `color` and `text`
(each default `""`). `attach.answer` calls it for the `screen` query
(`attach.wire.4`). *(ADR 0884)*

```ail rules=attach.wire.8
use std.attach
use std.screen

fn main()
    sc := screen.Screen(w: 100.0, h: 100.0, items: [screen.item(1, "button", "Pay", 0xcc2222, 10.0, 10.0, 80.0, 30.0)])
    byrole := parse_json("\{\"q\":\"screen\",\"token\":\"t0k\",\"role\":\"button\"}") else err
        assert(false)
        return
    shown := attach.screen_reply(byrole, sc)
    assert(shown.starts_with("\{\"v\":1,\"text\":\""))
    assert(shown.contains("button 'Pay', red"))
    atpoint := parse_json("\{\"q\":\"screen\",\"token\":\"t0k\",\"x\":12,\"y\":12}") else err
        assert(false)
        return
    assert(attach.screen_reply(atpoint, sc).contains("button 'Pay'"))
```

## The listener

**attach.wire.1** — `attach.serve.run(mut app)` listens on `127.0.0.1` only,
on a free port, and publishes `{"addr":"127.0.0.1:PORT","token":"..."}` in
`ail-attach-PORT.json`, created empty, restricted to mode 0600, then filled.
A file or link already at that path is removed first, and a file that can't
be restricted, or that is a link, fails with kind `attach` before the token
is written: in a shared directory another user may have left one there.
The file's directory is `$TMPDIR`; without `TMPDIR` it is `/tmp`, or on Windows
`%TEMP%`, the temporary folder inside the user's profile, whose access list
takes the place of the mode. The token is 24 random bytes in hex. Nothing
listens until `run` is called. `serve.open()` is the first half of `run` (the
listener and its file, as a `Served`) and `serve.run_on(s, mut app, cmd, args,
inbox, input)` the second, with the host program `cmd` and the `inbox` as
`app.run_with` takes them; `serve.run_with(mut app, cmd, args, inbox)` is both.
*(ADR 0884, ADR 1045)*

**attach.wire.6** — The listener thread never reads program state. It posts
each request line to the app's inbox as an `external` event from `attach`,
and the app answers between its other events with the observed values (the
`Observe` trait), the screen of its view tree (`std.screen.view`) and the
protocol reply. A client that sends nothing for 5 seconds is dropped. *(ADR 0884)*

**attach.wire.7** — When the window closes, or its host can't start, the
listener stops before `run` returns: a request not yet answered gets an empty
line, the connection in progress is closed after its reply, the socket is
closed and the discovery file is removed. A removal that fails is reported on
standard error (`attach: can't remove PATH: ERROR`) and `run` still returns the
window's own result. This holds on Linux, macOS and Windows. *(ADR 1045)*

```ail norun rules=attach.observe.4,attach.wire.1,attach.wire.6,attach.wire.7
use std.app
use std.attach
use std.attach.serve

struct Shop
    n int

impl app.App for Shop
    fn update(mut self, ev app.Event)
        n += 1

    fn view(self) app.Node
        app.label("hi")

impl attach.Observe for Shop
    fn observed(self) List[attach.Observed]
        [attach.observed("n", "int", "{n}")]

fn main() !
    mut s := Shop(n: 0)
    serve.run(mut s)?
```

**attach.wire.9** — `serve.make_token()` is the token of `attach.wire.1`: 48
lowercase hex digits (24 bytes) from the system's random source
(`std.crypto.2`, never the `std.random` generator); two calls give different tokens. `serve.token_path(port)`
is the discovery file of that port: `ail-attach-PORT.json` in `$TMPDIR`, else in
`$TEMP`, else in `/tmp`. Both are what `run` uses; a host that publishes its own
listener (`serve.open`, `attach.wire.1`) may call them. *(ADR 0884, ADR 1045)*

```ail rules=attach.wire.9
use std.attach.serve

fn main()
    a := serve.make_token()
    b := serve.make_token()
    assert_eq(a.chars().len(), 48)
    assert(a != b)
    for c in a.chars()
        assert("0123456789abcdef".contains("{c}"))
    assert(serve.token_path("4242").ends_with("ail-attach-4242.json"))
```

**attach.wire.10** — `serve.Watched` wraps an `app.App` that is also an
`attach.Observe` with the fields `inner`, `token`, `tr` (a `Tracker`), `hub`
(a `serve.Hub`), `w` and `h` (the window size for the screen model) and `input`
(whether `input` and `call` act, `attach.input.1`). It is the app that `run`
starts: its `update` answers an `external` event from `attach` as
`attach.wire.6` says, by sending the reply on `hub.replies`, and passes every
other event to `inner`; `Resize` also sets `w` and `h`. What the inner app asks of
its window (`hover`, `edge`, `size`, `popup`, `pick`, `menu_bar`, `drops`) it asks too. `serve.Hub.new()` makes
the bridge between the listener thread and the app: `lock` serialises requests,
`replies` carries each answer, and `stop` is set when the window closes
(`attach.wire.7`). A host may build a `Watched` itself to answer requests
without a listener. *(ADR 0884, ADR 0919, ADR 0986, ADR 1665)*

```ail rules=attach.wire.10
use std.app
use std.attach
use std.attach.serve as aserve

struct Shop
    n int

impl app.App for Shop
    fn update(mut self, ev app.Event)
        n += 1

    fn view(self) app.Node
        app.column([app.label("Cart"), app.button("pay", "Pay")])

impl attach.Observe for Shop
    fn observed(self) List[attach.Observed]
        [attach.observed("n", "int", "{n}")]

fn main()
    tok := aserve.make_token()
    mut w := aserve.Watched(inner: Shop(n: 0), token: tok, tr: attach.Tracker.new(), hub: aserve.Hub.new(), w: 300.0, h: 200.0, input: false)
    w.update(app.external("attach", "\{\"q\":\"observe\",\"token\":\"{tok}\"}"))
    assert_eq(w.hub.replies.recv() else "", "\{\"v\":1,\"rev\":1,\"values\":\{\"n\":0}}")
    w.update(app.press("pay"))
    assert_eq(w.inner.n, 1)
    w.update(app.external("attach", "\{\"q\":\"observe\",\"token\":\"wrong\"}"))
    assert((w.hub.replies.recv() else "").contains("wrong token"))
    assert_eq(w.inner.n, 1)
```

**attach.run.1** — `ail run FILE` builds a program that calls `app.run(` with
attach on, unless it is given `--no-attach` before the file (the `ail` script passes it to `prepare`, which attaches by default). `ail build
--attach` does the same for a built executable; without `--attach`, `ail build`
adds nothing. The build rewrites the source text before it is lowered: two
imports on new first lines, each `app.run(` call made a `std.attach.serve.run(`
call and each `app.run_with(` call a `std.attach.serve.run_with(` call (the same
arguments: the host program, its arguments and the program's inbox), and an
`impl attach.Observe` added for each non-generic
`impl app.App for T` that has none. A program that doesn't run an app, or that already uses the name `attach`
or `ail_serve` for another module, is built as written. *(ADR 0884)*

**attach.run.2** — If the rewritten program doesn't build, the build warns
`attach is off for this run` with the reason and builds the program as written.
Attach off adds no listener, no thread and no `observed` method (zero cost).
*(ADR 0884)*

**attach.run.3** — The cache key of a build includes whether attach is on.
*(ADR 0884)*

**attach.run.4** — A program that imports `std.gfx.host` on a line of its own
and calls `host.run(` is rewritten the same way: each `host.run(` call becomes a
`std.gfx.watch.run(` call and an `impl attach.Observe` is added for each
non-generic `impl gfx.Game for T` that has none, so `ail attach screen` and
`observe` work on a game's window (`std.gfx.10`). *(ADR 0979)*

```ail norun rules=attach.run.1,attach.run.2,attach.run.3
# ail run counter.ail            attach on: the socket is served
# ail run --no-attach counter.ail   attach off
# ail build --attach counter.ail -o counter
use std.app

struct Counter
    @observe n int

impl app.App for Counter
    fn update(mut self, ev app.Event)
        n += 1

    fn view(self) app.Node
        app.label("{n}")

fn main() !
    mut c := Counter(n: 0)
    app.run(mut c)?
```

## Input

**attach.input.1** — A program accepts `input` requests only when it was started
with `ail run --attach-input` (or with `AIL_ATTACH_INPUT=1` in its environment,
which is what the flag sets). Otherwise `input` gets an error reply that says to
start the program with `--attach-input`, and nothing changes. The flag is off
by default; a program started without it can never be driven. The token (`attach.wire.2`) and the 127.0.0.1-only listener
(`attach.wire.1`) apply as for every request. *(ADR 0919)*

**attach.input.2** — An `input` request is `{"v":1,"q":"input","token":T,"kind":K,...}`
whose other members are the fields of a `std.app` `Event` (`std.app.5`: `id`,
`text`, `x`, `y`, `dx`, `dy`, `ctrl`, `alt`, `shift`, `meta`). The program
handles the event between its own events, through its `update`, exactly as it
would one from the window. `id` is a control's own id (`Button("pay", ...)` is
`pay`) or the `#N` that `screen` shows for it; an id that names no control of
the view gets an error reply and nothing changes. A `value` member is an error:
a field's new text is `text`. The reply is `{"v":1,"applied":K}`; the agent reads the
result with `observe` or `screen`. A `popup` chooses the entry `text` of the menu
bar (`id` `menubar`, or omitted; `std.app.50`) or of the menu now open on canvas `id`
(`std.app.18`; an empty `text` dismisses it); an entry that is not there or is
disabled gets an error reply that lists the ones that can be chosen. An `open` drops
the file `text` at `x`, `y` of canvas `id` (`std.app.51`), and is refused when the app
takes no dropped files. *(ADR 0919, ADR 1665)*

**attach.input.3** — `kind` is one of `press`, `edit`, `submit`, `toggle`,
`click`, `scroll`, `key`, `popup` and `open`: what a person does at the window. Any other kind
(`start`, `resize`, `external`, or none) gets an error reply and changes nothing.
*(ADR 0919, ADR 1665)*

**attach.input.4** — An event can end the program (a quit key whose `update`
calls `io.exit`) before it replies. When the connection closes with no reply
and the program's socket then refuses connections, `ail attach input` prints
`{"v":1,"applied":K,"exited":true}` and exits 0, and `ail attach mcp`'s
`app_input` returns that line as its result. *(ADR 0919)*

```ail fragment rules=attach.input.1,attach.input.2,attach.input.3,attach.input.4
# ail run --attach-input shop.ail
# ail attach input kind=press id=pay
# ail attach input kind=edit id=name text=Ada
# ail attach input kind=click id=board x=40 y=12
# ail attach input kind=popup text=save            choose Save from the menu bar
# ail attach input kind=open id=edit text=/tmp/a.txt
# ail attach input kind=key text=q       {"v":1,"applied":"key","exited":true}
# ail attach screen role=button
```

**attach.input.5** — `attach.is_input(line)` is true when the request line is
JSON with `"q":"input"`. `attach.input_refusal(line, token, on)` is `""` when the
request may be applied, else the error reply that refuses it, in the order of
the checks: the line is not JSON, the token is missing or wrong
(`attach.wire.2`), `on` is false (`attach.input.1`), a `value` member is present, or
`kind` is not one of `attach.input.3`. `attach.input_unknown(id)` is the error
reply for an `id` that names no control, and `attach.input_applied(kind)` is
`{"v":1,"applied":K}` (`attach.input.2`). `on` is whether the program was started
with `--attach-input`. *(ADR 0919)*

```ail rules=attach.input.5
use std.attach

fn main()
    line := "\{\"q\":\"input\",\"token\":\"t0k\",\"kind\":\"press\",\"id\":\"pay\"}"
    assert(attach.is_input(line))
    assert(not attach.is_input("\{\"q\":\"observe\",\"token\":\"t0k\"}"))
    assert(not attach.is_input("not json"))
    assert_eq(attach.input_refusal(line, "t0k", true), "")
    assert(attach.input_refusal("not json", "t0k", true).contains("not JSON"))
    assert(attach.input_refusal(line, "other", true).contains("missing or wrong token"))
    assert(attach.input_refusal(line, "t0k", false).contains("input is off"))
    kind := "\{\"q\":\"input\",\"token\":\"t0k\",\"kind\":\"zap\",\"id\":\"pay\"}"
    assert(attach.input_refusal(kind, "t0k", true).contains("`kind` must be one of press, edit, submit"))
    assert(attach.input_unknown("pay").contains("no control `pay`"))
    assert_eq(attach.input_applied("press"), "\{\"v\":1,\"applied\":\"press\"}")
```

## Tools

An app offers actions in its own terms (`add(item, qty)`), so an agent need not
find and press the controls that do them.

**attach.tool.1** — `@tool` before a method `fn T.name(self or mut self, ...)` of a
non-generic struct `T` offers it to an attached agent. Its parameters are `int`,
`float`, `bool`, `str` or an enum without payloads; its result is nothing or a
type `attach.observe.1` allows, and it may fail (`!`). Its `##` doc describes it.
Without attach the method is an ordinary method. *(ADR 0986)*

**attach.tool.2** — Any other `@tool` function (a free function, one without
`self`, a generic one, or one with another parameter or result type) is a
compile-time error whose `help` gives the allowed shape. *(ADR 0986)*

```ail error=attach.tool.2 rules=attach.tool.2
struct Shop
    n int

@tool fn Shop.add_all(mut self, xs List[int])
    n += xs.len()

fn main()
    print(Shop(n: 0).n)
```

**attach.tool.3** — The generated `attach.Observe` (`attach.observe.4`) also
writes `tools(self) List[attach.Tool]`, one `Tool` per `@tool` method of `T` in
order (name, doc, parameter names and types, result type or `""`), and
`call(mut self, name, args)`. The defaults offer none. A `tools` request needs
only the token and answers `{"v":1,"tools":[{"name":N,"doc":D,"params":[{"name":P,"type":T}],"result":R}]}`.
*(ADR 0986)*

**attach.tool.4** — A `call` request is `{"v":1,"q":"call","token":T,"name":N,"args":{...}}`.
Like `input`, it is applied only when the program was started with
`--attach-input` (`attach.input.1`), else it gets an error reply and nothing runs.
The app runs the method between its events and replies `{"v":1,"result":JSON}`
(`null` for no result). Each argument is read by its parameter's type: a JSON
value, or text of it (`"2"` for an `int`, `"true"`, a variant's name); a missing
or wrong one, an unknown `name`, or a failure of the method gets an error reply
naming it. *(ADR 0986)*

```ail rules=attach.tool.1,attach.tool.3,attach.tool.4
use std.attach

struct Cart
    @observe total int

## Adds `qty` items; gives the new total.
@tool fn Cart.add(mut self, qty int) int
    total += qty
    total

impl attach.Observe for Cart

fn main()
    mut c := Cart(total: 0)
    print(c.tools()[0].doc)
    args := parse_json("\{\"qty\":\"2\"}") else Json.Obj([])
    print(c.call("add", args))
```

**attach.tool.5** — `ail attach [--port N] mcp` is an MCP server on stdio
(`initialize`, `ping`, `tools/list`, `tools/call`, as `ail mcp`) for the running
program: its tools are `app_observe`, `app_screen` and `app_input` (the queries)
and each of the program's `@tool` methods, with an input schema from the
parameter types (`int` an `integer`, `float` a `number`, `bool` a `boolean`,
others a `string`). A call is one attach request; its reply line is the result
text, an error result when it has `error`. *(ADR 0986)*

```ail fragment rules=attach.tool.5
# ail run --attach-input shop.ail
# ail attach tools
# ail attach call add qty=2
# claude mcp add shop -- ail attach mcp
```

**attach.tool.6** — The generated `tools` and `call` (`attach.tool.3`) are made of
these functions, which a hand-written `impl attach.Observe` may call too.
`attach.tool(name, doc, params, types, result)` builds a `Tool`;
`attach.tools_reply(tools)` is the `tools` reply of `attach.tool.3`.
`attach.query(line)` is the `q` of a request line, `""` when the line is not JSON
or has none. `attach.call_refusal(line, token, on)` is `""` when a `call` may
run, else the error reply: not JSON, a missing or wrong token, `on` false
(`attach.tool.4`), or no `name`. `attach.called(value)` is `{"v":1,"result":V}`
for result text `V`, and `attach.call_failed(why)`, `attach.no_tool(name)` and
`attach.bad_arg(name, param, ty)` are the error replies for a failed method, an
unknown tool and a missing or wrong argument. *(ADR 0986)*

**attach.tool.7** — `attach.arg_str`, `arg_int`, `arg_float` and `arg_bool` read
argument `k` of a call's `args` object as a type and give `none` when it is
missing or not that type. Each accepts the JSON value or text of it, so a shell
client's `qty=2` works: `arg_int` a number or a string of digits (a number with a
fraction is `none`), `arg_float` a number or a numeric string, `arg_bool` `true`
or `false` as JSON or as text. *(ADR 0986)*

```ail rules=attach.tool.6,attach.tool.7
use std.attach

fn main()
    t := attach.tool("add", "Adds.", ["qty"], ["int"], "int")
    assert_eq(attach.tools_reply([t]), "\{\"v\":1,\"tools\":[\{\"name\":\"add\",\"doc\":\"Adds.\",\"params\":[\{\"name\":\"qty\",\"type\":\"int\"}],\"result\":\"int\"}]}")
    assert_eq(attach.query("\{\"q\":\"tools\"}"), "tools")
    assert_eq(attach.query("not json"), "")
    line := "\{\"q\":\"call\",\"token\":\"k\",\"name\":\"add\"}"
    assert_eq(attach.call_refusal(line, "k", true), "")
    assert(attach.call_refusal(line, "k", false).contains("call is off"))
    assert(attach.call_refusal(line, "x", true).contains("wrong token"))
    assert(attach.call_refusal("\{\"q\":\"call\",\"token\":\"k\"}", "k", true).contains("needs `name`"))
    assert_eq(attach.called("3"), "\{\"v\":1,\"result\":3}")
    assert_eq(attach.call_failed("no"), "\{\"v\":1,\"error\":\"no\"}")
    assert(attach.no_tool("zap").contains("no tool `zap`"))
    assert(attach.bad_arg("add", "qty", "int").contains("needs `qty` as int"))
    a := parse_json("\{\"s\":\"hi\",\"i\":2,\"is\":\"7\",\"f\":1.5,\"fs\":\"2.5\",\"b\":true,\"bs\":\"false\"}") else Json.Obj([])
    assert_eq(attach.arg_str(a, "s") else "", "hi")
    assert_eq(attach.arg_int(a, "i") else 0, 2)
    assert_eq(attach.arg_int(a, "is") else 0, 7)
    assert(attach.arg_int(a, "f") == none)
    assert_eq(attach.arg_float(a, "f") else 0.0, 1.5)
    assert_eq(attach.arg_float(a, "fs") else 0.0, 2.5)
    assert(attach.arg_bool(a, "b") else false)
    assert(not (attach.arg_bool(a, "bs") else true))
    assert(attach.arg_bool(a, "s") == none)
```

## The client

**attach.cli.1** — `ail attach` with no argument prints `127.0.0.1:PORT` for each
program whose discovery file is in the directory of `attach.wire.1` (`$TMPDIR`, else
`/tmp`, or `%TEMP%` on Windows), one per line; exit status 1 with a message when there is none. `ail attach
[--port N] observe|screen|heap|tools|input [key=value ...]` sends that query to the program,
with the token from its discovery file, and prints the reply line. The pairs are
the request's members: `x`, `y`, `w`, `h`, `dx`, `dy`, `budget` and `since` are numbers,
`ctrl`, `alt`, `shift` and `meta` are `true` or `false`,
`names` is a comma-separated list, anything else is a string (`role`, `color`,
`text`, `kind`, `id`). `ail attach call TOOL [key=value ...]` sends a `call` whose
pairs are the arguments, each as text (`attach.tool.4`). *(ADR 0884, ADR 0986, ADR 1045)*

**attach.cli.2** — With several programs published, `--port N` names one; without it
the command stops with exit status 2 and says so. A connection or protocol error is
exit status 2.

**attach.cli.3** — The exit status is 1 when the reply is an error reply (it has an
`"error"` member), otherwise 0. The client sends no query but those of
`attach.wire.4`; only `input` and `call` act (`attach.input.1`, `attach.tool.4`).

```ail fragment rules=attach.cli.1,attach.cli.2,attach.cli.3
# ail attach                              127.0.0.1:41873
# ail attach screen role=button budget=200
# ail attach observe names=n,total since=3
```
