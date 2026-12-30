# How to

Short, checked answers to the things programs do most. `ail ask how WORDS`
finds one by its title or its words (`api.find.6`); every block is checked by
`tools/check-doc-snippets.py`. Each section is a `##` title, a `Words:` line the
search also reads, and one block.

## sort descending
Words: sort order largest first reverse biggest highest

`sorted(by:)` takes a key; negate a number to flip the order. For any other
type, sort and then reverse in place.

```ail fragment
xs := [3, 1, 2]
down := xs.sorted(by: |x| -x)
mut names := ["b", "a", "c"].sorted()
names.reverse()
print(down)
print(names)
```

## sort descending, ties in input order
Words: sort descending largest first ties stable order reverse biggest highest

`xs.sorted().reversed()` reverses tied elements too. Sort by a key that
flips the order and the sort (stable) keeps ties in input order. `-x` traps on
the smallest `int`; `~x` (`-x - 1`) flips the order and never overflows.

```ail
struct Row
    name str
    n int

fn main()
    rows := [Row(name: "a", n: 2), Row(name: "b", n: 5), Row(name: "c", n: 2), Row(name: "d", n: 5)]
    for r in rows.sorted(by: |r| ~r.n)
        print("{r.name} {r.n}")
```

## fail with text
Words: error str fail text message no result void Err raise throw Fail

`int ! str` fails with `return "text"`. With no result, or a `str` result, use
the standard `Fail` (err.fail.1): `! Fail` and `return Fail(msg: "text")`;
`e.msg` is the text. `str ! str` is not allowed.

```ail
fn check(n int) ! Fail
    if n < 0
        return Fail(msg: "negative: {n}")

fn parse(s str) int ! str
    n := s.to_int() else return "not a number: {s}"
    n

fn main() !
    check(1)?
    print(parse("7")?)
```

## option has no map
Words: optional map option some none transform unwrap default

An optional has no `map` and none of its value's methods. Bind it, or give a
default; a default in parentheses takes a method.

```ail fragment
o := "42".to_int()
if v := o
    print(v + 1)
n := o else 0
print(n)
names := ["ann", "bob"]
print((names.last() else "").len())
```

## sort by key
Words: sort list order by field property custom comparator

```ail fragment
words := ["ccc", "a", "bb"]
print(words.sorted(by: |w| w.len()))
```

## loop with index
Words: for each element index position counter enumerate

```ail fragment
xs := ["a", "b"]
for i, x in xs.enumerate()
    print("{i}: {x}")
```

## command-line program: arguments, stderr, exit code
Words: cli command line argv args arguments parameters flags usage stderr exit status code tool

`env.args()` is the words after the program; the program name is not included.
`io.eprint` writes to standard error and adds a newline. `io.exit(code)` ends the
program. A helper declared `never` ends in `io.exit`, and its call fits where a
value is expected (type.never.2).

```ail
fn usage(why str) never
    io.eprint("usage: add A B ({why})")
    io.exit(2)

fn main()
    args := env.args()
    if args.len() != 2
        usage("two numbers")
    a := args[0].to_int() else usage("not a number: {args[0]}")
    b := args[1].to_int() else 0
    print(a + b)
```

## exit with a code
Words: exit status code quit stop terminate end program fail process

`main` returning gives status 0; `fn main() !` failing gives 1. `io.exit(code)`
ends at once with `code` (0 to 255) after flushing standard output.

```ail fragment
ok := false
if not ok
    io.exit(3)
```

## print to stderr
Words: stderr standard error eprint print error message warning log diagnostics

`io.eprint(value)` is `print` for standard error: it adds a newline.

```ail fragment
io.eprint("warning: no input")
print("result")
```

## sum that may overflow int (BigInt)
Words: overflow big integer bigint large numbers 64-bit int128 i128 u128 huge sum factorial

`int` is 64-bit and overflow traps. `x.checked_add(y)` gives `none` on overflow;
`bigint.BigInt` never overflows and needs no `use`. It takes `+ - * / %`, unary `-`,
`<` and `"{b}"`; `bigint.from_int(n)` brings an `int` in and `as_int()` gives an
`int?` back (std.bigint.4).

```ail
fn main()
    mut total := bigint.from_int(0)
    for n in [9000000000000000000, 9000000000000000000]
        total += bigint.from_int(n)
    print(total)
    print(total > bigint.from_int(0))
    print(total.as_int() else 0)
```

## read a file by lines
Words: read open text file lines each line

```ail fragment
text := fs.read_text("data.txt") else
    print("cannot read data.txt")
    return
for line in text.lines()
    print(line)
```

## read lines from standard input
Words: stdin standard input console lines read all

```ail fragment
for line in io.read_all().lines()
    print(line)
```

## write a file
Words: write save create text file

```ail fragment
fs.write_text("out.txt", "hello\n") else
    print("cannot write out.txt")
```

## string to int
Words: parse convert number integer text str int

`to_int()` gives an `int?`; `else` supplies the fallback.

```ail fragment
n := "42".to_int() else 0
print(n)
```

## build a string in a loop
Words: string builder concatenate append join pieces accumulate

There is no `+` for strings. Push the parts to a list and join once.

```ail fragment
mut parts := List[str]()
for i in 0..3
    parts.push("item {i}")
print(parts.join(", "))
```

## leave nested loops
Words: break out of nested loops both loops exit early find pair label outer

Label the outer loop and `break` or `continue` it by name (expr.loop.10). In a
function, `return` leaves every loop.

```ail
fn main()
    xs := [1, 2, 3]
    mut pair := (0, 0)
    outer: for i in 0..xs.len()
        for j in 0..xs.len()
            if i != j and xs[i] + xs[j] == 5
                pair = (i, j)
                break outer
    print(pair)
```

## count down or by a step
Words: reverse range backwards descending loop step by every other decrement rev downto

A range only counts up by one, and has no `rev` or `step_by`. Use `while`, or
loop over `xs.reversed()`.

```ail fragment
mut i := 10
while i > 0
    print(i)
    i -= 3
for x in [1, 2, 3].reversed()
    print(x)
```

## digit value of a character
Words: char to int digit number value ord parse character numeric

`c.to_digit(10)` is the digit's value as an `int?`; `c.code()` is the code
point (55 for `'7'`). There is no `c.to_int()`.

```ail fragment
mut total := 0
for c in "a1b22".chars()
    d := c.to_digit(10) else continue
    total += d
print(total)
```

## join two lists
Words: concatenate append lists plus add prepend spread extend combine merge

There is no `+` for lists. `xs.concat(ys)` gives a new list and leaves both
as they are; `xs.extend(ys)` grows a `mut` list in place.

```ail fragment
xs := [1, 2]
both := [0].concat(xs).concat([3, 4])
print(both)
print(xs)
```

## print and round a float
Words: float format decimal places round truncate integer whole number precision

A whole `float` prints with `.0`. `round()` gives a `float` (halves away from
zero), `to_int()` cuts toward zero, and `{x:.2}` fixes the decimals.

```ail fragment
x := 7.0 / 2.0
print(x)               # 3.5
print(x.round())       # 4.0
print(x.to_int())      # 3
print("{x:.2}")        # 3.50
```

## fixed-width columns
Words: pad align column table width truncate cut left right justify report

Padding and width specs never cut a longer value; cut it first with `slice`.

```ail fragment
name := "widget-long-name"
cell := if name.len() > 8 then name.slice(0, 8) else name
print("[{cell.pad_right(8, ' ')}][{42:>6}]")
```

## text with braces and quotes
Words: json literal brace curly escape quote string interpolation object

A literal `{` is `\{`; `}` is plain. Inside `{ }` the code is plain code, so
its quotes are not escaped.

```ail fragment
id := 3
tags := ["a", "b"]
print("\{\"id\": {id}, \"tags\": \"{tags.join(", ")}\"}")
print("\{}")
```

## count occurrences
Words: count frequency histogram tally words how many each

```ail fragment
counts := "a b a".split(" ").counts()
print(counts)
```

## group by key
Words: group multimap list per key bucket

```ail fragment
mut groups := Map[str, List[int]]()
groups.push("even", 2)
groups.push("odd", 1)
groups.push("even", 4)
print(groups)
```

## default for a missing map key
Words: map get default missing key lookup else zero

`m.get(k)` takes only the key and gives a `V?`.

```ail fragment
ages := {"ann": 31}
age := ages.get("bob") else 0
print(age)
```

## split and trim text
Words: split text separator trim whitespace tokens words parse csv

```ail fragment
parts := "a, b ,c".split(",")
for p in parts
    print(p.trim())
```

## wait some time
Words: sleep delay pause wait milliseconds

```ail fragment
time.sleep_ms(100)
```

## one-line if with several arms
Words: ternary conditional expression inline elif else if chain one line

`if ... then ... elif ... then ... else ...` is one expression; the final `else`
is required (expr.if.8).

```ail fragment
n := -3
sign := if n > 0 then "pos" elif n < 0 then "neg" else "zero"
print(sign)
```

## operators on your own type
Words: operator overloading plus add vector arithmetic impl Add trait

`impl Add for V` with `fn add(self, o V) V` gives `a + b` and `a += b`. The
others are `Sub`, `Mul`, `Div`, `Rem` and `Neg` (unary `-`) (trait.op.1).

```ail
struct V
    x int
    y int

impl Add for V
    fn add(self, o V) V
        V(x: x + o.x, y: y + o.y)

fn main()
    mut a := V(x: 1, y: 2)
    a += V(x: 3, y: 4)
    print(a)
```

## collect results from many tasks
Words: parallel fan out gather join all results spawn list of tasks handles wait all map concurrently workers threads errors first error fail fast errgroup

A task handle can't go in a list (conc.task.5). Run one call per element on
all cores and keep the results, in order, with a `par` comprehension. To
start tasks yourself and wait them all, add each to a `TaskGroup[T]` and call
`g.wait_all()?` for the `List[T]`, in the order added (conc.task.8).

```ail
fn count_to(n int) int
    mut total := 0
    for i in 0..n
        total += i
    total

fn main()
    sizes := [10, 20, 30]
    sums := [count_to(n) par for n in sizes]
    print(sums)
```

```ail
fn square(n int) int
    n * n

fn main() !
    g := TaskGroup[int]()
    for n in [3, 4, 5]
        g.add(spawn square(n))
    print(g.wait_all()?)
```

Tasks that can fail go in a `TaskGroup[T ! E]`, with the errors named.
`wait_all()` fails with the first error in the order the tasks were added and
cancels the tasks added after that one (conc.task.8).

```ail
error struct BadInput "bad input {n}"
    n int

fn parse(n int) int ! BadInput
    if n < 0
        return BadInput(n: n)
    n * 10

fn main() !
    g := TaskGroup[int ! BadInput]()
    for n in [1, 2, 3]
        g.add(spawn parse(n))
    print(g.wait_all()?)
```

## change one value for each item on every core
Words: par for parallel loop ref cell scratch buffer per iteration lend mut element write through ref outside the iteration conc.par.33

A `par for` may not write through a `ref` from outside the iteration (conc.par.33): two
iterations could reach one cell. Keep the values in a list of plain values, give the list
to a function as a `mut` parameter, and lend each iteration its own element.

```ail
struct Buf
    xs List[int]

fn fill(mut b Buf, i int) int
    b.xs.push(i * i)
    b.xs.len()

fn fill_all(mut bufs List[Buf], n int) List[int]
    mut out := [0 for _ in 0..n]
    par for i in 0..n
        out[i] = fill(mut bufs[i], i)
    out

fn main()
    mut bufs := [Buf(xs: []) for _ in 0..4]
    print(fill_all(mut bufs, 4))
```

Not `bufs List[ref Buf]` with `fill(bufs[i], i)`: that is the error. A list kept inside
a `ref` struct is lent the same way, `fill_all(mut owner.bufs, n)`, with no copy.

## worker pool
Words: worker pool channel jobs queue fixed number of workers fan out fan in producer consumer spawn threads send recv close

K workers read jobs from one `Channel`, send answers on another, and stop when the
jobs channel is closed. One task feeds the jobs and is waited; each answer carries
its index so the results can be put back in order. For one call per element and no
pool, a `par` comprehension is shorter (see "collect results from many tasks").

```ail
struct Job
    idx int
    n int

struct Done
    idx int
    sum int

fn work(n int) int
    mut total := 0
    for i in 0..n
        total += i
    total

fn worker(jobs Channel[Job], results Channel[Done])
    for j in jobs
        results.send(Done(idx: j.idx, sum: work(j.n)))

fn feed(jobs Channel[Job], sizes List[int])
    for i, n in sizes.enumerate()
        jobs.send(Job(idx: i, n: n))
    jobs.close()

fn main() ! Trapped
    sizes := [10, 20, 30, 40]
    jobs := Channel[Job](8)
    results := Channel[Done](8)
    mut sums := [0 for _ in 0..sizes.len()]
    g := TaskGroup()
    for _ in 0..2
        g.add(spawn worker(jobs, results))
    feeder := spawn feed(jobs, sizes)
    for _ in 0..sizes.len()
        d := results.recv() else break
        sums[d.idx] = d.sum
    feeder.wait()?
    print(sums)
```

## write JSON text
Words: json serialize stringify dump encode to string text output save write

`j.to_text()` is the compact JSON text of a `Json`; `print(j)` and `"{j}"` write
the same. A value with the `ToJson` derive: `v.to_json().to_text()`, or
`print_json(v)` to print it.

```ail
fn main()
    mut doc := Json.Obj([])
    doc.set("id", Json.Num(7.0))
    doc.set("tags", Json.Arr([Json.Str("a")]))
    print(doc.to_text())
    print(doc)
```

## serve HTTP: a web server
Words: http server listen port handler respond web request response status bind accept

`http.run(srv, handler)` answers every request with `handler` (a function from
`net.Request` to `net.Response`) until `srv.close()`. `http.serve(addr, handler)?`
listens and runs in one call. `net.serve("127.0.0.1:0")` takes a free port;
`srv.addr()` is the address. A spawn takes a call of a declared function
(conc.task.1), so the loop sits in its own `fn`.

```ail
use std.net
use std.net.http

fn hello(req net.Request) net.Response
    http.text(200, "hello {req.path}")

# A spawn takes a call of a declared function (conc.task.1).
fn serve_all(srv net.Server) ! Trapped
    http.run(srv, hello)?

fn main() !
    srv := net.serve("127.0.0.1:0")?
    t := spawn serve_all(srv)
    print(net.get("http://{srv.addr()}/hi")?.body)
    srv.close()
    t.wait()?
```

## HTTP routes with parameters and JSON
Words: http router route get post put delete path parameter :id json api rest body request web service endpoint

`mut r := http.router()` collects routes in order; the first match answers. A
pattern's `:id` is `req.param("id")` (`str?`), `*rest` takes the rest of the
path, `req.json()?` and `req.form()` read the body, `http.json(status, j)`,
`http.text`, `http.html`, `http.redirect` and `http.not_found()` build the
response. No route is `404`, a wrong method `405` with `allow`. `r.run(srv)?`
serves on a `net.Server`; `r.serve(addr)?` listens too.

```ail
use std.net
use std.net.http

struct Note
    id int
    text str

impl ToJson for Note

fn list(notes List[Note]) net.Response
    http.json(200, notes.to_json())

fn one(r http.Req, notes List[Note]) net.Response
    id := (r.param("id") else "").to_int() else
        return http.text(400, "id must be a number")
    for n in notes
        if n.id == id
            return http.json(200, n.to_json())
    http.not_found()

fn add(r http.Req) net.Response
    body := r.json() else err
        return http.text(400, "bad json: {err.message}")
    text := body.str("text") else
        return http.text(422, "missing text")
    http.json(201, Note(id: 3, text: text).to_json())

fn serve_all(r http.Router, srv net.Server) ! Trapped
    r.run(srv)?

fn main() !
    notes := [Note(id: 1, text: "milk"), Note(id: 2, text: "eggs")]
    mut r := http.router()
    r.get("/notes", |q| list(notes))
    r.get("/notes/:id", |q| one(q, notes))
    r.post("/notes", add)
    srv := net.serve("127.0.0.1:0")?
    t := spawn serve_all(r, srv)
    base := "http://{srv.addr()}"
    print(net.get("{base}/notes/2")?.body)
    made := net.post("{base}/notes", "\{\"text\": \"tea\"}", "application/json")?
    print("{made.status} {made.body}")
    print(net.get("{base}/notes/9")?.status)
    srv.close()
    t.wait()?
```

## test an HTTP router in a unit test
Words: http router test request handle unit test no sockets mock status 404 405 allow response check

`r.handle(request)` is the response a router gives a `net.Request`, with no
socket, so a test builds the request and checks the status and body.
`net.Request` has all nine fields: `method`, `path`, `query`, `headers`, `body`,
`peer`, `data` and `server` (`-1` for none).

```ail
use std.net
use std.net.http

fn ask(method str, path str, body str) net.Request
    net.Request(method: method, path: path, query: {}, headers: {}, body: body, peer: "", data: b"", server: -1)

fn show(r http.Req) net.Response
    http.text(200, "user {r.param("id") else "?"}")

@test
fn routes_answer()
    mut r := http.router()
    r.get("/users/:id", show)
    ok := r.handle(ask("GET", "/users/7", ""))
    assert(ok.status == 200)
    assert_eq(ok.body, "user 7")
    assert(r.handle(ask("GET", "/nope", "")).status == 404)
    wrong := r.handle(ask("POST", "/users/7", ""))
    assert(wrong.status == 405)
    assert_eq(wrong.headers["allow"], "GET, HEAD")

fn main()
    mut r := http.router()
    r.get("/users/:id", show)
    print(r.handle(ask("GET", "/users/7", "")).body)
```

## JSON for your own struct
Words: json derive tojson fromjson struct serialize deserialize encode decode to_json from_json impl number Json.Num attribute

There is no `@derive`. An `impl ToJson for T` and an `impl FromJson for T`
with no body write the conversions (json.derive.1-2). `Json` has the variants
`Null`, `Bool`, `Num(float)`, `Str`, `Arr` and `Obj`, and no `Int`: a number is
`Json.Num(0.5)`, and `n.to_json()` turns an `int`. `j.set(k, v)` adds a member
to a `mut Json`.

```ail
struct Job
    id int
    title str
    tags List[str]
    done bool

impl ToJson for Job
impl FromJson for Job

fn main() !
    t := Job(id: 1, title: "ship", tags: ["a", "b"], done: false)
    text := t.to_json().to_text()
    print(text)
    back := Job.from_json(parse_json(text)?)?
    print(back.title)
    mut doc := Json.Obj([])
    doc.set("count", 3.to_json())
    doc.set("ratio", Json.Num(0.5))
    doc.set("name", Json.Str("x"))
    print(doc)
```

## keep data in a database file
Words: database db sql sqlite table insert select query rows store persist file open exec transaction

`std.db` is a small SQL database in one file of its own format (not SQLite: other
tools can't open it, and `std.sqlite` only reads SQLite files). `db.open(path)?`
makes the file when it is missing, `db.memory()` keeps it in memory. `d.exec(sql,
params)?` runs statements and gives the rows changed, `d.query(sql, params)?` gives
`List[Row]`. `?` takes the values in `params`: `Text(s)`, `Int(n)`, `Real(x)`,
`Blob(b)` and `Null`. A column is read as an optional: `r.int("id")`, `r.str`,
`r.float`, `r.bytes`, `r.bool`. `d.begin()?` and `d.commit()?` group changes.

```ail
fn main() !
    mut d := db.memory()
    d.exec("CREATE TABLE IF NOT EXISTS notes (id INTEGER PRIMARY KEY, title TEXT NOT NULL, stars INTEGER)", [])?
    d.exec("INSERT INTO notes (title, stars) VALUES (?, ?)", [Text("milk"), Int(3)])?
    print(d.last_id())
    for r in d.query("SELECT id, title, stars FROM notes WHERE stars >= ? ORDER BY id", [Int(1)])?
        print("{r.int("id") else 0} {r.str("title") else ""}")
    d.close()
```

## sort a map's keys or values
Words: map sorted keys sort order dictionary count top by value largest sorted()

A map has no `sorted`. Sort its keys: `m.keys().sorted()` for key order,
`m.keys().sorted(by: |k| -m[k])` for the largest value first; `m.top(n)` gives
the `n` keys with the largest counts.

```ail
fn main()
    counts := {"pear": 2, "apple": 5, "fig": 2}
    for k in counts.keys().sorted()
        print("{k} {counts[k]}")
    by_count := counts.keys().sorted(by: |k| -counts[k])
    print(by_count)
```

## read a large file in chunks
Words: read file chunks buffer stream large big binary read_into reuse fixed size blocks bytes at a time

`r.read_into(mut buf, n)?` (experimental) replaces the contents of a `List[u8]`
the caller keeps with up to `n` bytes and returns the count, 0 at the end, so
the loop makes no new buffer for each chunk (std.file.12). `r.read(n)?` gives a
new `bytes` each time and shares the same position.

```ail
use std.file

fn main() !
    path := "{fs.temp_dir()}/how-to-chunks.bin"
    fs.write_bytes(path, bytes.zeros(600000))?
    mut r := file.open(path)?
    mut buf := List[u8]()
    mut total := 0
    while true
        n := r.read_into(mut buf, 262144)?
        if n == 0
            break
        total += n
    r.close()
    fs.remove(path)?
    print(total)
```

## dot product of 8-bit or 4-bit weights
Words: dot product quantized int8 i8 u8 4-bit nibble packed weights activations bytes GGUF Q4_0 Q8_0 Q4_K integer sum kernel

On two `bytes`, `w.dot_i8(x)` is the exact `int` sum of the signed products and
`w.dot_u8i8(x)` reads `w` as unsigned (type.bytes.19). `w.dot_u4i8(x)`
(experimental) takes 4-bit weights packed two to a byte against `2 * w.len()`
activations: low nibbles meet the first half of `x`, high nibbles the second
(type.bytes.23). A slice such as `w[a..b]` is read in place. Lengths that do not
match trap. A row of GGUF blocks is one call, `w.dot_q4_0(x)`, `dot_q8_0` or
`dot_q4_k`, giving one sum a block (type.bytes.25); the caller multiplies in
the scales.

```ail
fn main()
    w := b"\x01\x02\xff\x80"
    x := b"\x03\x04\x05\x02"
    print(w.dot_i8(x))
    print(w.dot_u8i8(x))
    print(w[..2].dot_i8(x[2..]))
    packed := b"\x21\x43"
    print(packed.dot_u4i8(x))
```

## moving coat, cape, long hair or rope
Words: cloth coat cape skirt hair rope chain garment swing sway wind physics character 3d gfx3d washing line

`std.chains` (experimental) moves points that hang in chains: they lag behind,
swing past and catch the wind. Every frame `cloth.set` takes where each chain
hangs and where its points are at rest, three numbers a place in the world
(std.chains.2); `cloth.step(dt, air)` moves them; `cloth.point(id, chain, n)`
reads one. `linked` and `ring` make a skirt, `tied` a washing line, `bodies`
are capsules the cloth lies against (std.chains.6). `gfx3d.pose_chains` turns
the joints of a mesh to the points (std.gfx3d.97); the whole way to a picture
is in `docs/design/gfx3d-chains.md`.

```ail
use std.chains

fn main()
    mut cloth := chains.chains()
    cape := cloth.add(chains.Garment(chains: 1, points: 2, length: 0.4))
    for f in 0..60
        x := f.to_float() / 60.0 * 1.4
        cloth.set(cape, [x, 1.4, 0.0], [x, 1.0, 0.0, x, 0.6, 0.0])
        cloth.step(1.0 / 60.0, chains.Air(wx: -3.0))
    hem, _, _ := cloth.point(cape, 0, 1)
    print("the hem trails: {hem < 1.35}")
```

## a coat or skirt on a walking character
Words: coat skirt dress cloth garment body joints legs walk character skinned pose knee clip through leg 3d gfx3d wear

`std.gfx3d.wear` (experimental) hangs a garment of `std.chains` on the joints
of a body (std.gfx3d.134). `mesh` is the coat as the body alone bends it, with
joints and weights; the chains' joints start at `first`. A `wear.Limb` for each
leg and `between: 3` keep the cloth out of a leg that steps forward
(std.chains.13). `hang` comes before the step and `bend` after it. A program
with a picture is in `docs/design/gfx3d-chains.md`.

```ail
use std.chains
use std.gfx3d
use std.gfx3d.wear

fn main()
    mut mesh := gfx3d.box(0.4, 0.5, 0.3)
    for _ in 0..mesh.vertex_count()
        mesh.joints.extend([0, 0, 0, 0])
        mesh.weights.extend([1.0, 0.0, 0.0, 0.0])
    leg := wear.Limb(
        joint: 1,
        from: gfx3d.v3(0.0, 0.2, 0.0),
        to: gfx3d.v3(0.0, -0.6, 0.0),
        wide: 0.1,
        narrow: 0.08,
    )
    garment := chains.Garment(chains: 2, points: 1, length: 0.5, linked: true, between: 3)
    roots := [-0.2, 0.25, 0.15, 0.2, 0.25, 0.15]
    rest := [-0.2, -0.25, 0.15, 0.2, -0.25, 0.15]
    mut cloth := chains.chains()
    mut coat := wear.worn(mut cloth, garment, mesh, roots, rest, 2, limbs: [leg])
    # Every frame: the body's joints, here the hips and a leg 10 cm forward.
    forward := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.1), color: 0).model()
    mut pose := [gfx3d.identity(), forward]
    coat.hang(mut cloth, pose)
    cloth.step(1.0 / 60.0, chains.Air())
    coat.bend(cloth, mut pose)
    _, _, z := cloth.point(coat.id, 0, 0)
    print("{pose.len()} joints; the leg takes the cloth along: {z > 0.17}")
```

## draw a 3-D frame smaller to hold the frame rate
Words: gfx3d shrink upscale enlarge resolution fps frame rate turn slow camera

Name the factors once, prepare, then set `scene.shrink` for the frames that
need it (std.gfx3d.133); `set_upscale` is the same for every frame
(std.gfx3d.99). It pays when the graphics card, not the processor, is what
limits the frame: a smaller picture saves only the card's work. On an RTX 3070,
with 4 ms of each frame on the processor, a 1080p frame took 7.1 ms drawn at
full size, 6.8 from 864 lines and 6.6 from 720; a 1440p frame took 8.5 ms, 8.1
from 1152 and 7.6 from 960. Naming factors keeps a set of pictures for each
size, so it costs card memory.

```ail
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    r.prepare_shrinks([1.25, 1.5])
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 1.0, 3.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 16.0 / 9.0),
        [],
        0x203040,
    )
    r.prepare(scene, 320, 180)?
    turning := true
    scene.shrink = if turning then 1.5 else 1.0
    picture := r.render_enlarged(scene, 320, 180, 320, 180)?
    print("{picture.width} {picture.height}")
```

## choose 3-D quality for a player's machine
Words: gfx3d quality level settings low medium high ultra slow computer card fps performance benchmark menu

Build the scene at its best, make one of it for each level, and let `level_for`
draw them behind the loading screen (std.gfx3d.146, std.gfx3d.147);
`level_steps()` also has the better levels drawn smaller (std.gfx3d.150). Save
the level's name and `drawn` with `r.card()` and the window's size. Late frames while playing
are for the budget of `std.gfx3d.detail` (std.gfx3d.148). The whole program,
and what each level and effect costs, is in `docs/design/gfx3d-quality.md`.

```ail
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    r.prepare_shrinks([1.25, 1.5])
    mut best := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 1.0, 3.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 16.0 / 9.0),
        [],
        0x203040,
    )
    best.bloom = gfx3d.Bloom()
    levels := gfx3d.level_steps()
    mut scenes := List[gfx3d.Scene]()
    for level in levels
        mut scene := best
        scene.at_level(level)
        scenes.push(scene)
    r.prepare_all(scenes, 320, 180)?
    print(levels[r.level_for(scenes, 320, 180, 16.7)?].name)
```

## a 3D model drawn with fewer triangles far away
Words: lod level of detail levels mesh simplify decimate reduce triangles polygons coarse far distance near faster 3d gfx3d model game

`std.gfx3d.simplify` makes the coarser meshes from the finest one, and
`std.gfx3d.detail` picks the one to draw by how tall a thing stands on the
screen. Give both the same list `from`: pixels tall, finest first
(std.gfx3d.106, .122). Make the levels in a task as the model loads, or in a
build: 53,000 triangles take a tenth of a second, too long for a frame.
`off: 2.0` suits people, the usual 1.0 suits buildings; `opaque: false` is for
a texture with holes, such as leaves. Clear `mesh.uvs` when no texture goes on
the mesh. Fixed things take the same meshes by distance, with
`renderer.set_detail`. A whole street is in `tools/job3d/village.ail`.

```ail
use std.gfx3d
use std.gfx3d.detail
use std.gfx3d.simplify

fn coarser(near gfx3d.Mesh, from List[float]) List[gfx3d.Mesh]
    [far.mesh for far in simplify.levels(near, from, off: 2.0)]

fn main() ! Trapped
    path := [gfx3d.v3((n.to_float() * 0.2).sin() * 0.2, n.to_float() * 0.045, 0.0) for n in 0..40]
    mut near := gfx3d.tube(path, 0.1)
    near.uvs.clear()
    # Level 0 from 400 pixels tall, 1 from 120, 2 from 12; smaller is not drawn.
    from := [400.0, 120.0, 12.0]
    making := spawn coarser(near, from)
    # ... the game goes on loading, then:
    mut levels := making.wait()?
    levels.insert(0, near)
    # A game adds each to its renderer: `renderer.add_mesh(level)`.
    mut d := detail.detail()
    kind := d.kind(detail.Kind(from: from))
    eye := gfx3d.v3(0.0, 1.7, 0.0)
    camera := gfx3d.camera(eye, gfx3d.v3(0.0, 1.7, -1.0), 60.0, 16.0 / 9.0)
    # Every frame: once the view, then a pick for each thing.
    d.view(gfx3d.scene(camera, [], 0x9db4c8), 1080.0, 1.0 / 60.0)
    close := d.pick(kind, 0, gfx3d.v3(0.0, 0.9, -3.0), 1.8)
    far := d.pick(kind, 1, gfx3d.v3(0.0, 0.9, -30.0), 1.8)
    print("near: level {close.level}, far: level {far.level}")
    print("fewer triangles: {levels[far.level].triangle_count() < levels[0].triangle_count() / 4}")
```
