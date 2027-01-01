# 17. Standard modules

Chapter key: `std`

> **Status:** Specified. Every standard module below has numbered rules and
> a runnable example. Modules with a chapter of their own are linked in the
> index under Imports.

The standard modules reach the machine through small, typed functions whose
failures are values (ADR 0157). There is no string-typed shell.

## Imports

**std.use.1** — `use std.NAME` imports the standard module `NAME`, available
under the name `NAME`, or under `d` with `use std.NAME as d` (`mod.use.1`).
The modules built into the compiler are `compress`, `crypto`, `env`, `fs`,
`hash`, `hw`, `io`, `mem`, `net`, `os`, `path`, `proc`, `random`, `regex`,
`task`, `tensor`, `time`, `tz` and `ui`.
The modules written in AIL are `std.app`, `std.args`, `std.attach`, `std.audio`, `std.barcode`,
`std.base32`, `std.base58`, `std.bigint`, `std.bitset`, `std.bloom`, `std.bpe`, `std.cbor`, `std.cron`,
`std.csv`, `std.db`, `std.decimal`, `std.encoding`, `std.feed`, `std.file`, `std.gfx`, `std.gfx3d`, `std.gpu`, `std.graphql`, `std.html`,
`std.humanize`, `std.i18n`, `std.ini`, `std.jobs`, `std.jwt`, `std.kv`, `std.lane`, `std.log`,
`std.lru`, `std.markdown`, `std.mcp`, `std.msgpack`, `std.net.http`, `std.neural`, `std.oauth2`, `std.onnx`, `std.ordcoll`,
`std.protobuf`, `std.qr`, `std.resilience`, `std.screen`, `std.semver`, `std.sqlite`, `std.stats`,
`std.tar`, `std.template`, `std.term`, `std.test`, `std.textdiff`, `std.textwrap`, `std.throttle`,
`std.time.date`, `std.toml`, `std.unicode`, `std.url`, `std.uuid`, `std.validate`, `std.wasm`,
`std.xml` and `std.yaml`, and the submodules in the index below; they are imported by their whole
path (`use std.time.date`) and used under the last name (`date`).
Those in the index below need no `use` either (`std.use.4`).
The full set of import paths, which the compiler's module list
(`AIL_STD_MODULES`) holds, and the name each is used under:

| Import path | Used as |
|---|---|
| `std.app`, `std.args`, `std.attach`, `std.audio`, `std.barcode`, `std.base32`, `std.base58`, `std.bigint`, `std.bitset`, `std.bloom`, `std.bpe`, `std.cbor`, `std.cron`, `std.csv`, `std.db`, `std.decimal`, `std.encoding`, `std.feed`, `std.file`, `std.gfx`, `std.gfx3d`, `std.gpu`, `std.graphql`, `std.html`, `std.humanize`, `std.i18n`, `std.ini`, `std.jobs`, `std.jwt`, `std.kv`, `std.lane`, `std.log`, `std.lru`, `std.markdown`, `std.mcp`, `std.msgpack`, `std.neural`, `std.oauth2`, `std.onnx`, `std.ordcoll`, `std.protobuf`, `std.qr`, `std.resilience`, `std.screen`, `std.semver`, `std.sqlite`, `std.stats`, `std.tar`, `std.template`, `std.term`, `std.test`, `std.textdiff`, `std.textwrap`, `std.throttle`, `std.toml`, `std.unicode`, `std.url`, `std.uuid`, `std.validate`, `std.wasm`, `std.xml`, `std.yaml` | the last name (`csv`) |
| `std.net.http`, `std.time.date` | `http`, `date` |
| `std.media.webm`, `std.video.vp9`, `std.audio.opus`, `std.image`, `std.image.avif`, `std.image.gif`, `std.image.jpeg`, `std.image.jxl`, `std.image.ops`, `std.image.png`, `std.image.webp` | `webm`, `vp9`, `opus`, `image`, `avif`, `gif`, `jpeg`, `jxl`, `imageops`, `png`, `webp` |
| `std.attach.serve`, `std.audio.conv`, `std.audio.device`, `std.audio.fft`, `std.audio.limiter`, `std.audio.loudness`, `std.audio.pitch`, `std.audio.resampler`, `std.cloud.s3`, `std.db.mysql`, `std.db.postgres`, `std.db.redis`, `std.gfx.host`, `std.gfx3d.metal`, `std.gfx3d.render`, `std.gfx3d.soft`, `std.gfx3d.spirv`, `std.gfx3d.viewport`, `std.gfx3d.vulkan`, `std.gpu.conv`, `std.gpu.dense`, `std.gpu.decode`, `std.gpu.layer`, `std.gpu.kquant`, `std.gpu.kv8`, `std.gpu.quant`, `std.gpu.token`, `std.gfx.watch`, `std.net.fileserve`, `std.net.grpc`, `std.net.http2`, `std.net.imap`, `std.net.jar`, `std.net.smtp`, `std.net.sse`, `std.net.web`, `std.net.websocket`, `std.screen.cells`, `std.screen.pixels`, `std.screen.view`, `std.ui.widgets` | the last name, and always with `use` (`std.use.4`) |
| `std.media.webm`, `std.media.mp4`, `std.video.vp9`, `std.video.h264`, `std.audio.opus`, `std.audio.aac`, `std.image`, `std.image.avif`, `std.image.gif`, `std.image.jpeg`, `std.image.jxl`, `std.image.ops`, `std.image.png`, `std.image.webp` | `webm`, `mp4`, `vp9`, `h264`, `opus`, `aac`, `image`, `avif`, `gif`, `jpeg`, `jxl`, `imageops`, `png`, `webp` |
| `std.attach.serve`, `std.audio.device`, `std.cloud.s3`, `std.db.mysql`, `std.db.postgres`, `std.db.redis`, `std.gfx.host`, `std.gfx3d.metal`, `std.gfx3d.render`, `std.gfx3d.soft`, `std.gfx3d.spirv`, `std.gfx3d.viewport`, `std.gfx3d.vulkan`, `std.gpu.conv`, `std.gpu.dense`, `std.gpu.decode`, `std.gpu.layer`, `std.gpu.kquant`, `std.gpu.kv8`, `std.gpu.quant`, `std.gpu.token`, `std.gfx.watch`, `std.net.fileserve`, `std.net.grpc`, `std.net.http2`, `std.net.imap`, `std.net.jar`, `std.net.smtp`, `std.net.sse`, `std.net.web`, `std.net.websocket`, `std.screen.cells`, `std.screen.pixels`, `std.screen.view`, `std.ui.widgets` | the last name, and always with `use` (`std.use.4`) |

`use std` itself, or any `std.NAME` that is not in the index, is a
compile-time error that lists the modules. *(ADR 0157, ADR 1126)*

### Index of the standard modules

One line per module: what it is for, and the rules that define it. `ail ask
std WORDS` finds a function by what it does, and `ail card std.NAME` prints
its signatures.

**Experimental modules.** A module first released after 0.2.0 is *experimental* in 0.3: its names, signatures
and behaviour may change in a minor release. Each is tested like the others. The experimental modules are
`std.barcode`, `std.base32`, `std.base58`, `std.bitset`, `std.bloom`, `std.bpe`, `std.cbor`, `std.cloud.s3`, `std.cron`,
`std.db`, `std.db.mysql`, `std.db.postgres`, `std.db.redis`, `std.decimal`, `std.encoding`, `std.feed`, `std.gpu`, `std.gpu.conv`, `std.gpu.dense`, `std.gpu.decode`, `std.gpu.layer`, `std.gpu.kquant`, `std.gpu.kv8`, `std.gpu.quant`, `std.gpu.token`, `std.graphql`,
`std.html`, `std.humanize`, `std.i18n`, `std.image`, `std.image.gif`, `std.image.jpeg`, `std.image.ops`,
`std.image.png`, `std.image.webp`, `std.ini`, `std.jobs`, `std.jwt`, `std.lane`, `std.lru`, `std.markdown`, `std.msgpack`,
`std.net.acme`, `std.net.fileserve`, `std.net.grpc`, `std.net.http2`, `std.net.imap`, `std.net.smtp`, `std.net.sntp`,
`std.net.sse`,
`std.net.web`, `std.net.websocket`, `std.neural`, `std.oauth2`, `std.onnx`, `std.ordcoll`, `std.protobuf`, `std.qr`, `std.resilience`,
`std.semver`, `std.sqlite`, `std.stats`, `std.tar`, `std.template`, `std.textdiff`, `std.textwrap`,
`std.throttle`, `std.unicode`, `std.url`, `std.uuid`, `std.validate`, `std.wasm`, `std.xml`, `std.chains`,
`std.font`, `std.image.avif`, `std.image.jxl`, `std.media.mp4`, `std.net.dns`, `std.net.psl`, `std.pick`,
`std.plist`, `std.safetensors`, `std.sched`, `std.video.h264`, `std.gfx3d`, `std.kit` and every module under these
two, and the modules under `std.audio` other than `std.audio.device` and `std.audio.opus`. The signing,
key exchange and authenticated encryption of `std.crypto` (`std.crypto.5` to `std.crypto.11`) and the TLS
server of `std.net` (`std.net.46` to `std.net.49`) are experimental too, and unaudited ([ADR
1305](../decisions/1305-experimental-std-modules.md)).

| Module | For | Rules |
|---|---|---|
| `fs`, `file`, `kv`, `db` | files, streaming files, a key-value file, an SQL database | `std.fs`, `std.file`, `std.kv`, `std.db` (PostgreSQL and MySQL clients: [std-postgres.md](std-postgres.md), [std-mysql.md](std-mysql.md)) (a PostgreSQL client: [std-postgres.md](std-postgres.md)) |
| `redis` | a Redis client: RESP2 and RESP3, typed commands, pipelines, pub/sub, a pool (`use std.db.redis`) | [std-redis.md](std-redis.md) |
| `env`, `path`, `os`, `proc` | environment, paths, signals, processes | `std.env`, `std.path`, `std.os`, `std.proc` |
| `hash`, `crypto`, `compress`, `bigint` | digests, keys, zip and gzip, big integers | `std.hash`, `std.crypto`, `std.compress`, `std.bigint` |
| `io`, `log`, `args`, `term`, `test` | standard streams, logging, flags, terminal, test fixtures | `std.io`, `std.log`, `std.args`, `std.term`, `test.stub` ([19](19-testing.md)) |
| `net`, `net.http`, `net.smtp`, `mcp` | TCP, TLS, HTTP, routing, mail, tool servers | `std.net`, [std-net-http.md](std-net-http.md), [std-net-smtp.md](std-net-smtp.md), `std.mcp` |
| `net.web` | cookies, sessions, CSRF, CORS, file uploads | [std-net-web.md](std-net-web.md) |
| `net.acme` | ACME certificates for automatic HTTPS (`use std.net.acme`) | [std-net-acme.md](std-net-acme.md) |
| `net`, `net.http`, `mcp` | TCP, TLS, HTTP, HTTP/2 server, routing, tool servers | `std.net`, [std-net-http.md](std-net-http.md), [std-net-http2.md](std-net-http2.md) (`use std.net.http2`), `std.mcp` |
| `net`, `net.http`, `net.imap`, `mcp` | TCP, TLS, HTTP, routing, mail reading, tool servers | `std.net`, [std-net-http.md](std-net-http.md), [std-net-imap.md](std-net-imap.md), `std.mcp` |
| `net`, `net.http`, `net.imap`, `net.smtp`, `mcp` | TCP, TLS, HTTP, routing, mail, tool servers | `std.net`, [std-net-http.md](std-net-http.md), [std-net-imap.md](std-net-imap.md), [std-net-smtp.md](std-net-smtp.md), `std.mcp` |
| `time`, `time.date`, `tz`, `random` | clock, calendar, zones, randomness | `std.time`, `std.date`, `std.tz`, `std.random` |
| `csv`, `toml`, `yaml`, `xml`, `feed`, `html`, `ini`, `markdown`, `regex`, `Json` | text formats and patterns | `std.csv`, [std-feed.md](std-feed.md), `std.toml`, `std.yaml`, [std-xml.md](std-xml.md), [std-html.md](std-html.md), [std-ini.md](std-ini.md), [std-markdown.md](std-markdown.md), [std-regex.md](std-regex.md), [std-json.md](std-json.md) |
| `cbor`, `msgpack` | binary formats into and out of `Json` | [std-cbor.md](std-cbor.md), [std-msgpack.md](std-msgpack.md) |
| `csv`, `toml`, `yaml`, `xml`, `feed`, `ini`, `graphql`, `regex`, `Json` | text formats and patterns | `std.csv`, [std-feed.md](std-feed.md), `std.toml`, `std.yaml`, [std-xml.md](std-xml.md), [std-ini.md](std-ini.md), [std-graphql.md](std-graphql.md), [std-regex.md](std-regex.md), [std-json.md](std-json.md) |
| `csv`, `toml`, `yaml`, `xml`, `html`, `ini`, `markdown`, `regex`, `Json` | text formats and patterns | `std.csv`, `std.toml`, `std.yaml`, [std-xml.md](std-xml.md), [std-html.md](std-html.md), [std-ini.md](std-ini.md), [std-markdown.md](std-markdown.md), [std-regex.md](std-regex.md), [std-json.md](std-json.md) |
| `textwrap` | display width, wrap, indent, aligned tables, natural sort | [std-textwrap.md](std-textwrap.md) |
| `textdiff` | line, patience and word diffs, unified patches, edit distance | [std-textdiff.md](std-textdiff.md) |
| `decimal` | exact base-10 numbers for money, rounding modes | [std-decimal.md](std-decimal.md) |
| `cron` | cron expressions: parse, next and previous firing, time zones | [std-cron.md](std-cron.md) |
| `ordcoll` | ordered map and set (floor, ceiling, range), indexed priority queue with decrease-key | [std-ordcoll.md](std-ordcoll.md) |
| `humanize` | thousands separators and decimal marks for five locales, percentages, compact numbers, byte sizes, ordinals, relative times | [std-humanize.md](std-humanize.md) |
| `oauth2` | OAuth 2.0 client: PKCE, code, client credentials, refresh, device flow | [std-oauth2.md](std-oauth2.md) |
| `qr` | QR codes: encode text or bytes, matrix, text art, SVG | [std-qr.md](std-qr.md) |
| `semver` | versions and version ranges | [std-semver.md](std-semver.md) |
| `lru` | bounded least-recently-used and expiring caches | [std-lru.md](std-lru.md) |
| `tar` | tar archives, plain and gzipped | [std-tar.md](std-tar.md) |
| `jwt` | signed tokens (JWS): HMAC, hooks for EdDSA and ES256, claims checks (unaudited) | [std-jwt.md](std-jwt.md) |
| `resilience` | retry with backoff, circuit breaker, deadlines | [std-resilience.md](std-resilience.md) |
| `barcode` | 1D barcodes: Code 128, Code 39, EAN-13, UPC-A, 2 of 5; widths, decode, text art, SVG | [std-barcode.md](std-barcode.md) |
| `wasm` | WebAssembly binary modules: read, check, write | [std-wasm.md](std-wasm.md) |
| `neural` | the Apple Neural Engine through Core ML: write a model, compile, load and run it (experimental) | [std-neural.md](std-neural.md) |
| `protobuf` | Protocol Buffers wire format, `.proto` schemas, typed messages as `Json` | [std-protobuf.md](std-protobuf.md) |
| `onnx` | read ONNX model files: nodes with attributes, initializers as little-endian bytes, inputs and outputs | [std-onnx.md](std-onnx.md) |
| `stats` | mean, median, stdev, percentile, histogram | [std-stats.md](std-stats.md) |
| `throttle` | token bucket, sliding-window limiter, paced channels | [std-throttle.md](std-throttle.md) |
| `pick` | run the fastest of several equal forms, timed per site | [std-pick.md](std-pick.md) |
| `sched` | the machine's compute units and a learned split of a site's rows between them (experimental) | [std-sched.md](std-sched.md) |
| `font` | read fonts (TrueType, OpenType metrics, collections, WOFF 1): cmap, advances, kerning, names, variable axes; TrueType outlines, text masks, strokes, painting on an image | [std-font.md](std-font.md) |
| `bitset`, `bloom` | dense bit sets, Bloom filters | [std-bitset.md](std-bitset.md), [std-bloom.md](std-bloom.md) |
| `bpe` | byte-level BPE tokenizers (GPT-2, Qwen2, Llama 3 patterns) | [std-bpe.md](std-bpe.md) |
| `encoding` | WHATWG text encodings: decode and encode Shift_JIS, GBK, Big5, EUC-JP, EUC-KR, ISO-8859-x, windows-125x, UTF-16; streaming decoder | [std-encoding.md](std-encoding.md) |
| `jobs` | background job queue: workers, priorities, delays, retries, recurring jobs | [std-jobs.md](std-jobs.md) |
| `sqlite` | rows of SQLite 3 database files: tables, rowids, indexes (no SQL) | [std-sqlite.md](std-sqlite.md) |
| `url` | URLs: parse, resolve, percent-encoding, queries | [std-url.md](std-url.md) |
| `validate` | email, IDNA and Punycode, E.164 phone, IP and CIDR, host names, Luhn and card numbers | [std-validate.md](std-validate.md) |
| `uuid`, `base32`, `base58` | UUIDs v4 and v7; Base32 and Base58 text for bytes | [std-uuid.md](std-uuid.md), [std-base32.md](std-base32.md), [std-base58.md](std-base58.md) |
| `template` | text templates: `{{name}}`, `#each`, `#if`, HTML escaping on by default | [std-template.md](std-template.md) |
| `net.sse` | Server-Sent Events: server streams and a reconnecting client | [std-sse.md](std-sse.md) |
| `unicode` | normalization (NFC, NFD), case folding, grapheme clusters, display width, line and word breaking | [std-unicode.md](std-unicode.md) |
| `i18n` | message catalogs: `.po`, `.mo`, JSON, plural rules, fallback, `{name}` holes | [std-i18n.md](std-i18n.md) |
| `cloud.s3` | S3-compatible object storage: SigV4, get/put/list, multipart, presigned URLs | [std-cloud-s3.md](std-cloud-s3.md) |
| `once` | process-wide `int` constants set once and readable inside `par` | `once.set(name, v)`, `once.get(name)` ([11](11-concurrency.md), `conc.par.25`) |
| `gc` | a collector hint, the collector's pause counts and heap pages readied ahead | `gc.hint()`, `gc.stats()`, `gc.tune(goal_mb, growth)`, `gc.reserve(mb)` ([06](06-memory.md), `mem.gc.8`, `mem.gc.9`, `mem.gc.13`) |
| `tensor`, `mem`, `hw` | arrays of numbers, memory for C, fences | `std.tensor`, `std.mem`, [13](13-unsafe.md), [14](14-ffi.md) |
| `ui`, `app`, `kit`, `gfx`, `gfx3d`, `screen`, `audio`, `attach` | windows, apps, drawn widgets, graphics, sound, agent control | `std.ui`, [std-app.md](std-app.md), [std-kit.md](std-kit.md), [std-gfx.md](std-gfx.md), [std-gfx3d.md](std-gfx3d.md), [std-screen.md](std-screen.md), [std-audio.md](std-audio.md), [std-attach.md](std-attach.md) |
| `webm`, `vp9`, `opus` | media formats | [std-webm.md](std-webm.md), [std-vp9.md](std-vp9.md), [std-opus.md](std-opus.md) |
| `h264`, `mp4`, `aac` | H.264 and AAC-LC encoding, MP4 writing | [std-h264.md](std-h264.md), [std-mp4.md](std-mp4.md), [std-aac.md](std-aac.md) |
| `image`, `imageops`, `png` | an RGBA8 image; resize, crop, rotate, composite and draw on it; PNG decode and encode, APNG animation | [std-image.md](std-image.md), [std-imageops.md](std-imageops.md), [std-png.md](std-png.md) |
| `jpeg` | JPEG decode (baseline, progressive) and EXIF orientation | [std-jpeg.md](std-jpeg.md) |
| `Heap`, `Deque`, `Grid` | collections in the prelude, no `use` | `type.heap`, `type.deque` ([04](04-types.md)) |

**std.use.2** — A standard module's functions and types are referred to by
qualified name, `fs.read_text(path)` and `fs.IoError` (`mod.use.2`). A
module is not a value, and naming a function or type the
module doesn't have is a compile-time error. When the name is another
library's spelling of a standard function that takes the same arguments
(`fs.mkdir` for `fs.make_dir`, `json.loads` for `parse_json`, `yaml.load` for
`yaml.parse`), the diagnostic's fix is the rename and it is certain
(`fix.auto.1`). When the AIL form differs in shape or unit (`fs.is_dir`,
`time.sleep`, `random.choice`, `math.sqrt`), the help names the form and
nothing is rewritten. The help for an unknown item of a standard module lists
the module's `pub` items, functions first. *(ADR 0157, ADR 1357)*

**std.use.3** — Two imports in one file MUST NOT make modules available under
the same name. A local may reuse the name of a module imported with `use`; it
hides the module until its block ends (`expr.bind.5`). *(ADR 0157, ADR 1121)*

**std.use.4** — Every standard module of the index is in scope under its own
name without a `use` line: those built into the compiler, and those written
in AIL under their last name (`csv`, `bigint`, `date`, `http`). A file that
writes `NAME.MEMBER` loads the module written in AIL; a file that also binds
`NAME` as a local, parameter or field loads it only when `MEMBER` is one of
the module's `pub` items, and `NAME.MEMBER` that names neither is a
compile-time error that says so. A module is not in scope in the files of a
module that declares a type, trait, function or constant with its name
(`mod.unit.6`), or in a file that imports something else under it. A local with the name hides the module to
the end of the local's block: calling a built-in module's function through it
is a compile-time error that says so. The parts of another module that are
not in the index (`std.attach.serve`, `std.audio.conv`, `std.audio.device`, `std.audio.fft`, `std.audio.limiter`,
`std.audio.loudness`, `std.audio.pitch`, `std.audio.resampler`, `std.cloud.s3`, `std.db.mysql`, `std.db.postgres`,
`std.db.redis`, `std.gfx.host`, `std.gfx.watch`, `std.gpu.conv`, `std.gpu.dense`, `std.gpu.decode`, `std.gpu.layer`, `std.gpu.kquant`, `std.gpu.kv8`, `std.gpu.quant`, `std.gpu.token`,
`std.net.acme`, `std.net.fileserve`, `std.net.grpc`, `std.net.http2`, `std.net.imap`, `std.net.jar`, `std.net.smtp`, `std.net.sse`,
`std.net.web`, `std.net.websocket`, `std.screen.cells`, `std.screen.pixels`, `std.screen.view`,
`std.ui.widgets`) still need `use`. `use std.NAME` stays valid and behaves as `std.use.1`.
*(ADR 0277, ADR 1126)*

```ail rules=std.use.4
fn main() !
    print(path.ext("notes.txt"))      # txt
    print(csv.parse("a,b\n")?)        # [["a", "b"]]: std.csv, no `use`
    print(date.is_leap(2024))         # true: std.time.date
```

## Errors

**std.err.1** — A failure of `std.fs` is the error struct `fs.IoError`, with
fields `path str` (the path the function was given) and `kind fs.IoKind`,
the enum `NotFound`, `Permission`, `Exists`, `IsDir`, `NotDir`, `NotEmpty`,
`InvalidUtf8`, `Other`. A failure to start a process is the error struct
`proc.ProcError`, with fields `cmd str` and `kind proc.ProcKind`: the
variants of `fs.IoKind` in the same order, then `TimedOut` (a process killed
at its time limit, `std.proc.2`) and `Cancelled` (`proc.run` in a cancelled
task, `conc.cancel.2`). A kind is the same for the same failure on every
platform, and is told apart with `==` or an exhaustive `match`
(`expr.match.2`). Every kind of the standard library is an enum
(`type.enum.7`). `std.net` fails with `net.NetError` (`std.net.4`).
*(ADR 0158, ADR 0282, ADR 0321, ADR 1068)*

```ail rules=std.err.1
use std.fs

fn load(path str) str ! fs.IoError
    fs.read_text(path)? "loading {path}"

fn main()
    text := fs.read_text("notes.txt") else err
        match err.kind
            NotFound => print("no {err.path} yet")
            Permission => print("{err.path} is locked")
            Exists | IsDir | NotDir | NotEmpty | InvalidUtf8 | Other => print("{err.kind}")
        ""
    print(text)
```

## Files: `std.fs`

**std.fs.1** — `read_text(path str) str ! IoError` returns the whole file as
text. A directory fails with `is_dir`; a file that isn't UTF-8 fails with
`invalid_utf8`. *(ADR 0157)*

**std.fs.2** — `write_text(path str, text str) ! IoError` creates the file or
replaces its contents. *(ADR 0157)*

**std.fs.3** — `append_text(path str, text str) ! IoError` creates the file
or adds to its end. *(ADR 0157)*

**std.fs.4** — `exists(path str) bool` is whether anything exists at the
path. *(ADR 0157)*

**std.fs.5** — `list_dir(path str) List[str] ! IoError` returns the names
(not paths) of the directory's entries, sorted by their bytes. *(ADR 0157)*

**std.fs.6** — `remove(path str) ! IoError` removes a file or an empty
directory. A directory with entries fails with `not_empty`; nothing removes
a tree. *(ADR 0157)*

**std.fs.7** — `make_dir(path str) ! IoError` creates a directory and any
missing parents. An existing directory is not a failure. *(ADR 0157)*

**std.fs.8** — `walk(dir str) List[str] ! IoError` returns every file
below `dir` at any depth, each as `dir` joined with its path below it
(`path.join`), sorted by bytes. Directories are not listed, names that start
with `.` are, and a symbolic link to a directory is listed, not followed.
Any directory that can't be read fails with that directory's path. On Linux
and macOS a directory below `dir` whose path is longer than the system accepts
is one of these, with kind `other`. *(ADR 0281)*

**std.fs.9** — `glob(pattern str) List[str]` returns the existing paths
that match `pattern`, sorted by bytes, without duplicates. The pattern's
components are split at `/` (and at `\` on Windows). On Windows a pattern
that starts with a drive and a separator (`C:\`) is absolute, as one that
starts with a separator is everywhere. In a component, `*` matches any run of
characters and `?` exactly one, and neither matches a leading `.` unless
the component starts with `.`; any other character matches itself. A whole
component `**` matches zero or more directories (not starting with `.`),
and a trailing `**` matches everything below. A component with `*` or `?`
goes through a link to a directory, as a literal one does; `**` does not. A
pattern that ends in `/` matches directories only (links to one included),
returned without the `/`. A pattern starting with `/`
is absolute; otherwise paths are relative to the working directory and are
returned without a leading `./`. The directories a pattern names before its
first `*`, `?` or `[` stand in each result as the pattern writes them, so on
Windows their `\` stays `\`; the names found below are joined with `/`.
Directories that can't be read are
skipped, so `glob` never fails. *(ADR 0281, ADR 1362)*

**std.fs.10** — `metadata(path str) Metadata ! IoError` returns
`struct Metadata { size int, modified_ms int, is_dir bool }`: the size in
bytes (`0` for a directory), the last modification time in milliseconds
since 1970-01-01T00:00:00Z, and whether it is a directory. Symbolic links
are followed. *(ADR 0281)*

**std.fs.11** — `rename(from str, to str) ! IoError` moves a file or
directory, replacing a file at `to`. *(ADR 0281)*

**std.fs.12** — `copy(from str, to str) ! IoError` copies the file `from`
to `to`, replacing a file there. When `from` is a directory, `copy` copies
the tree: `to` and its parents are made when missing, files already there are
replaced, other files there are kept, and entries are copied in name order.
A symbolic link is copied as the file it points to; a link to a directory
fails with `other` at that path, and so does copying a directory into itself.
For `rename` and `copy`, a failure's
`path` is `from` when `from` is missing, else the path that failed.
*(ADR 0281, ADR 0751)*

**std.fs.13** — `read_bytes(path str) bytes ! IoError` reads the whole file
as `bytes`, whatever it holds. It fails as `read_text` does, and never because
of the contents. A regular file of any size is read into one allocation of its
size. *(ADR 0415)*

**std.fs.14** — `write_bytes(path str, data bytes) ! IoError` writes `data`
to the file, creating it or replacing its contents; `append_bytes(path str,
data bytes) ! IoError` adds `data` at the end, creating the file if needed.
They fail as `write_text` and `append_text` do. *(ADR 0415)*

**std.fs.15** — A path that doesn't exist fails with kind `not_found`.
This is so for `read_text`, `list_dir` and `remove`, and for every other call
on a missing path. *(ADR 0158)*

**std.fs.16** — Reading a directory as a file, such as `read_text(".")`, fails
with kind `is_dir`. *(ADR 0158)*

**std.fs.17** — `list_dir` of a file, not a directory, fails with kind
`not_dir`. *(ADR 0158)*

**std.fs.18** — `remove` of a directory that still holds entries fails with
kind `not_empty`; remove the entries first. *(ADR 0158)*

**std.fs.19** — `read_text` of a file whose bytes aren't UTF-8 fails with kind
`invalid_utf8`; `read_bytes` reads the same file as it is. *(ADR 0158)*

**std.fs.20** — `exists` is the kind when a path names an existing file where
the call needs a new directory: `make_dir` of a path that is a file fails with
`exists`. (`make_dir` of an existing directory succeeds.) *(ADR 0783)*

**std.fs.21** — `permission` is the kind when the OS refuses the access: a read,
write or remove the process has no right to. It is the same on every platform.
*(ADR 0783)*

**std.fs.22** — `other` is the kind for an OS failure that has none of the kinds
above. A program that reads `other` gets the path and the kind, not the OS text.
*(ADR 0783)*

**std.fs.23** — `scan(root str, same_device bool) Scan ! IoError` walks the
tree below `root` once and returns `struct Scan { entries List[Entry], skipped
List[str] }`, with `struct Entry { path str, size int, alloc int, modified_ms
int, inode int, device int, links int, is_dir bool, is_link bool, mode int }`
(`mode`: std.fs.50). It lists
every file, directory and link below `root` (not `root` itself) in pre-order,
each directory's names sorted by bytes, each `path` being `root` joined with
the path below it (`path.join`). Links are not followed: an entry that is a
link has `is_link` true, and `size` is that of the link. `size` is the length
in bytes (`0` for a directory), `alloc` the bytes allocated on disk for the
entry itself, which is what deleting it frees (a sparse, compressed or cloned
file may differ from `size`), `inode` and `device` identify the file so a hard
link seen twice can be counted once, and `links` is its hard-link count.
`modified_ms` is as in `std.fs.10`. With `same_device` true, a directory on a
different device than `root` is listed but not entered. A directory that can't
be read is listed, entered no further, and its path added to `skipped`; only a
`root` that can't be read fails. The result does not depend on how the walk is
scheduled, so an implementation may read subtrees in parallel. *(ADR 0927)*

**std.fs.24** — `volume(path str) Volume ! IoError` returns `struct Volume {
total int, free int }`: the size in bytes of the volume holding `path` and the
bytes a program without privilege can still write to it. *(ADR 0928)*

**std.fs.25** — `read_range(path str, offset int, len int) bytes ! IoError`
reads up to `len` bytes starting at byte `offset`. It returns fewer at the end
of the file and an empty `bytes` when `offset` is at or past it. A negative
`offset` or `len` traps. It fails as `read_bytes` does (`std.fs.15`,
`std.fs.16`). *(ADR 0929)*

**std.fs.26** — `trash(path str) ! IoError` moves a file or a whole directory
to the user's trash, so the user can put it back: `~/.Trash` (or the volume's
`.Trashes`) on macOS, the freedesktop trash with its `.trashinfo` on Linux, the
Recycle Bin on Windows. On Linux the `.trashinfo` records the deletion time in UTC. A name already in the trash gets a unique suffix. It
never copies or deletes: when no trash on the volume can be written, it fails
with kind `other`. *(ADR 0929)*

**std.fs.27** — `scan_count() ScanCount` returns `struct ScanCount { entries
int, bytes int }`: how many entries every `fs.scan` (std.fs.23) in the program
has listed so far, and the sum of their `alloc`. Both only grow, a directory's
entries at a time, from `0` before the first scan; another task may read them
while a scan runs, to show its progress. The two counts are read one after the
other, not as one snapshot, so `bytes` may already include entries that
`entries` does not yet. *(ADR 0992)*

**std.fs.36** — `map(path str) bytes ! IoError` returns the whole file as a
read-only `bytes` view onto the file's pages, with no copy and no read up
front: the system pages in only what the program touches, so a file larger
than memory can be searched or indexed. The view reads exactly like
`read_bytes` (`len`, `b[i]`, slices, `find`, `==`) and fails like it, with kind
`not_found`, `permission` or `is_dir`. The mapping is private and lasts to the
end of the process; the collector never scans or frees it. A file changed by
another process while mapped may show the change, and one truncated while
mapped may stop the program on access (like C `mmap`), so map files that
other programs are not writing. On Windows the system refuses to truncate or
delete a file while it is mapped. An empty file gives an empty `bytes`. If the
system refuses the mapping, the result is an ordinary copy with the same
contents. *(ADR 1016)*

```ail norun rules=std.fs.36
use std.fs

fn main() !
    log := fs.map("big.log")?                 # no read yet
    print(log.find(b"ERROR"))                 # pages in what the search touches
```

**std.fs.42** — `will_need(view bytes, at int, n int)` asks the system to page in the `n` bytes of `view` from
index `at` before the program touches them, for a `view` that `map` (`std.fs.36`) returned: `madvise` with
`MADV_WILLNEED` on Linux and macOS (the range widened to whole pages). A range outside the view is clipped,
and an `n` that is not positive or a range with nothing in it does nothing. It has no result and never changes what the view
holds, so a program's output does not depend on it; the system may ignore it, and on Windows it does nothing. On
bytes that are not a view it is harmless. It returns at once, and Linux reads only about the disk's read-ahead size
(often a few MiB) for one call: a program that wants a large file in memory asks in pieces from a task, or waits
with `fs.prefault` (`std.fs.58`). It is experimental in 0.3 (`std.fs.42` may change in a minor release). *(ADR 1331)*

```ail norun rules=std.fs.42
use std.fs

fn main() !
    w := fs.map("model.bin")?
    fs.will_need(w, 0, 1048576)               # start reading the first MiB
    fs.will_need(w, 4096, 1048576)            # or one tensor's pages
    print(w[0])
```

**std.fs.43** — `drop(view bytes, at int, n int)` lets the system take the pages of the range out of memory
(`madvise` with `MADV_DONTNEED`; on Windows `VirtualUnlock`, which takes the pages out of the working set): the
mapping is private and read-only, so a page touched again is read from the file again with the same contents. `lock(view bytes, at int, n int) ! IoError` pins the pages of the range in
memory (`mlock`; on Windows `VirtualLock`) so that the system does not page them out, and `unlock(view, at, n) ! IoError` releases the pin
(`munlock`). The range is clipped to the view and widened to whole pages as in `std.fs.42`, and an empty range
does nothing, and on bytes that are not a view `drop` does nothing. A `lock` the system refuses (the limit on locked memory, no permission) fails with the kind of its
error; on Windows that kind is `other`. None changes what a view
holds. They need `fs` like the other `fs` functions and are experimental in 0.3. *(ADR 1331)*

```ail norun rules=std.fs.43
use std.fs

fn main() !
    w := fs.map("model.bin")?
    fs.lock(w, 0, 1048576)?                   # keep the first MiB resident
    fs.drop(w, 1048576, 4194304)              # let the next 4 MiB go
    fs.unlock(w, 0, 1048576)?
    print(w[0])
```

**std.fs.44** — `unmap(view bytes)` releases a view that `map` returned: its file pages and its hold on the file
go, so a server that maps files as they come and go does not keep them. The view's length stays readable, but every
copy of the `bytes` is unusable afterwards: reading an element of it faults and ends the program (the address range
stays reserved with no access, not freed for reuse, so nothing is ever read or written wrongly). A second `unmap` of
the same view, and an `unmap` of a `bytes` that is not a view (`read_bytes`, a literal), do nothing. On Windows
it does nothing. It is experimental in 0.3. *(ADR 1331)*

```ail norun rules=std.fs.44
use std.fs

fn main() !
    cache := fs.map("prefix.cache")?
    print(cache[0])
    fs.unmap(cache)                           # `cache` must not be read again
```

**std.fs.56** — *(experimental)* Three additions for mapped files (ADR 1400).
`fs.will_need_ranges(view bytes, ranges List[int])` is `fs.will_need` (`std.fs.42`) for each pair
`ranges[2 * i]` (an offset) and `ranges[2 * i + 1]` (a length), in the order of the list, so the system starts
reading the pages in the order the program will touch them; an unpaired last entry is ignored, and it is a hint with
no result and no effect on what the program prints. `fs.map_shared(path str, len int) bytes ! IoError` maps the first
`len` bytes of the file (`len` of 0 or less: the whole file) as `fs.map` does (`std.fs.36`), but the pages are the
file's own (`MAP_SHARED`, still read-only for the program's reads): bytes written to the file afterwards, by this
process (`fs.write_at`, `std.fs.34`) or another, show through the view, and the pages live in the system's file
cache, not in the program's heap, so the system can drop them under pressure. The file must already hold `len`
bytes, or the call fails with kind `other`: a view past the end of its file would fault. To grow a cache, extend
the file with `write_at`, map again with the larger `len` and `fs.unmap` (`std.fs.44`) the old view; no bytes are
copied. A file made shorter while it is mapped faults when the missing part is read, as in any program that maps a
file. On Windows the view is a read-only view of the file's own mapping (`FILE_MAP_READ` over `PAGE_READONLY`), which the system keeps coherent with `WriteFile`, so writes show through as on the other systems (checked on ail-win, kksimp/ail#1951).
`fs.map_all(paths List[str]) bytes ! IoError` maps files that belong together (a model split into parts) one after
the other as one view, read as `fs.map`'s (`std.fs.36`): the first file starts at 0 and each other one at the next
multiple of 65536 after the end of the one before, on every system; the bytes between are 0, and the view ends
where the last file does. The first file that cannot be mapped gives the error; an empty list gives empty `bytes`.
`fs.unmap` releases the whole view. On Windows the result is a copy of the files for now. *(ADR 1400)*

```ail norun rules=std.fs.56
use std.fs

fn main() !
    v := fs.map_shared("prefix.cache", 4096)?
    fs.will_need_ranges(v, [0, 1024, 3072, 1024])   # the first and last KiB first
    fs.write_at("prefix.cache", 4096, b"next block")?
    w := fs.map_shared("prefix.cache", 4106)?      # the same pages, plus the new block
    fs.unmap(v)
    print(w[4096])
    both := fs.map_all(["part-1.bin", "part-2.bin"])?   # part 2 starts at a multiple of 65536
    print(both.len())
```


**std.fs.58** — *(experimental)* `prefault(view bytes, at int, n int) int` pages in the `n` bytes of `view` from
index `at` now, before it returns, and answers how many bytes of `view` the range covers (clipped to the view as in
`std.fs.42`; 0 for an empty range). Where `will_need` (`std.fs.42`) only asks, `prefault` waits: Linux has the kernel
read and map every page (`madvise` with `MADV_POPULATE_READ`, Linux 5.14 and later), which reads ahead as it goes;
where that is refused, and on macOS and Windows, one byte of each page is read in order. Pages already in the page
cache are only mapped. A program whose first use of a large file touches it at random (a mixture model's experts)
calls it at load so the work after it never waits on a fault; to stay within memory it passes `n` no larger than the
memory it can spare. It never changes what the view holds; on bytes that are not a view it reads them and does
nothing else. *(ADR 1651, provisional)*

```ail norun rules=std.fs.58
use std.fs

fn main() !
    w := fs.map("model.bin")?
    fs.will_need(w, 0, w.len())
    print(fs.prefault(w, 0, w.len()))         # the whole file is in memory now
```

**std.fs.59** — *(experimental)* `hold(view bytes, at int, n int) ! IoError` and `evict(view bytes, at int, n int)`
choose which parts of a mapped file stay in memory, for a program that reads more of the file, over and over, than fits.
`hold` keeps the pages of the range in memory until `evict` or `unmap`: locked as `fs.lock` (`std.fs.43`) does, and
where the system refuses that (the limit on locked memory, 8 MB for most accounts on Linux) as a copy of the program's
own at the same place in the view, which counts as the program's memory and does not show later changes to the file. It
fails when neither can be had: `fs.lock`'s error, on Windows always kind `other`, and for a `fs.map_shared` view where
the lock is refused. `evict` takes the pages of the range out of memory now, held and locked ones too, where `fs.drop`
leaves them in the system's file cache: Linux (`madvise` with `MADV_PAGEOUT`, 5.4 and later) puts them out of that cache
when this account owns the file or may write it and no other program has it mapped; otherwise, and on macOS and Windows,
it is `fs.unlock` and `fs.drop`. The range is clipped and widened to whole pages as in `std.fs.42`, so `evict` of a range
that ends inside a held page evicts that page. A page used again is read from the file again. Neither changes what the
view holds; an empty range, and bytes that are not a view, do nothing. *(ADR 1763, provisional)*

```ail norun rules=std.fs.59
use std.fs

fn main() !
    w := fs.map("model.bin")?                 # larger than memory, read from end to end again and again
    part := w.len() / 2
    fs.hold(w, 0, part)?                      # this half stays
    mut at := part
    while at < w.len()
        fs.will_need(w, at + 1048576, 1048576)
        print(w[at])
        fs.evict(w, at, 1048576)              # done with it: its memory is for the pages asked for
        at += 1048576
```

**std.fs.45** — `fd_open(path str, mode int) int ! IoError` opens `path` and returns a descriptor the program
must `fd_close`; it is the primitive under `std.file`, which a program normally uses instead. `mode` 0 opens for
reading, 1 creates the file or empties it, 2 creates it if missing and writes in place (nothing is emptied), 3 creates
it if missing and adds at the end. A `mode` outside 0 to 3 traps. Failures are those of `read_range` and `write_bytes`
(`not_found`, `permission`, `is_dir`). It acts the same on macOS, Linux and Windows. *(ADR 1341)*

**std.fs.46** — `fd_read(fd int, path str, off int, len int) bytes ! IoError` returns up to `len` bytes of the file
from byte `off`: fewer at the end of the file, none past it. It never allocates more than the file holds, and the
result is a fresh `bytes`. A negative `off` or `len` traps. `path` only names the file in a failure. *(ADR 1341)*

**std.fs.47** — `fd_write(fd int, path str, off int, data bytes) ! IoError` writes all of `data` at byte `off`; a
negative `off` writes at the descriptor's own position, which for `mode` 3 is the end of the file. A write or read
at an offset (this rule, `std.fs.46`, `std.fs.49`) may or may not move that position, so in modes 0 to 2 a negative
`off` after one writes at an unspecified place. *(ADR 1341, ADR 1669)*

**std.fs.48** — `fd_close(fd int)` releases the descriptor and cannot fail. A second use of the descriptor is a
program error; `std.file` never makes one. *(ADR 1341)*

**std.fs.49** — *(experimental)* `fd_read_into(fd int, path str, off int, buf List[u8], n int) int ! IoError` reads up to `n`
bytes from byte `off` into `buf`, which then holds exactly what was read (empty at the end of the file), and returns the
count. `buf` keeps its capacity and grows only when it is smaller than what the file can give; a file is never read past its
size. A negative `off` or `n` traps. `path` only names the file in a failure. *(ADR 1345)*

```ail norun rules=std.fs.49
use std.fs

fn main() !
    fd := fs.fd_open("in.bin", 0)?
    mut buf := List[u8]()
    n := fs.fd_read_into(fd, "in.bin", 0, buf, 4096)?
    print("{n} {buf.len()}")
    fs.fd_close(fd)
```

```ail norun rules=std.fs.45,std.fs.46,std.fs.47,std.fs.48
use std.fs

fn main() !
    fd := fs.fd_open("out.bin", 1)?
    fs.fd_write(fd, "out.bin", 0, b"abc")?
    fs.fd_close(fd)
    rd := fs.fd_open("out.bin", 0)?
    print(fs.fd_read(rd, "out.bin", 1, 8)?.len())      # 2
    fs.fd_close(rd)
```

**std.fs.50** — *(experimental)* `Entry` of `scan` (std.fs.23) has a last field `mode int`: the permission
bits (0 to 4095) of the entry itself, read from the stat the scan already makes, so a program that stores modes does not
call `fs.mode` (std.fs.28) per file. A link has its own bits, not its target's (`fs.mode` follows links). On Windows it is
what `fs.mode` gives: 292 for a read-only entry, else 438. *(ADR 1373)*

**std.fs.51** — *(experimental)* `sync_volume(path str) ! IoError` puts every change made so far on the file system that
holds `path` on the disk, in one call, so a program that has written many files calls it once before its commit point
instead of `sync` (std.fs.38) per file. `path` names a file or directory that exists. Linux: `syncfs`. macOS: `sync`, then
`fcntl(F_FULLFSYNC)`. Windows cannot flush a volume without administrator rights: the call fails with kind `other`, and
`sync` per file is the way there. It fails as `sync` does for a missing path (`not_found`) or one it may not open
(`permission`). It needs `fs` or `fs.write`. *(ADR 1373)*

**std.fs.52** — *(experimental)* `make_dir_one(path str) ! IoError` creates one directory and no parents: one system
call. It fails with `not_found` when the parent is missing and with `exists` when the path is taken, by a directory too,
where `make_dir` (std.fs.7) succeeds. An extractor that has made the parent uses it per entry. It needs `fs` or
`fs.write`. *(ADR 1373)*

```ail rules=std.fs.50,std.fs.51,std.fs.52
use std.fs

fn main() !
    root := fs.make_temp_dir("fs-batch")?
    fs.make_dir_one("{root}/a")?
    fs.make_dir_one("{root}/a") else err
        print(err.kind)                                     # exists
    fs.make_dir_one("{root}/x/y") else err
        print(err.kind)                                     # not_found
    fs.write_text("{root}/a/f.txt", "hi")?
    fs.set_mode("{root}/a/f.txt", 416)?
    s := fs.scan(root, false)?
    for e in s.entries
        if not e.is_dir
            print(e.mode)                                   # 416 (0o640)
    fs.sync_volume(root) else err
        print("sync_volume: {err.kind}")
    fs.remove("{root}/a/f.txt")?
    fs.remove("{root}/a")?
    fs.remove(root)?
```

**std.fs.57** — `write_atomic(path str, text str) ! IoError` replaces the file's contents
as one step: `text` goes to a new file in the same directory (`path` + `.tmp-` + 12 hex
digits), which is then renamed over `path` (std.fs.11). A reader, or a run after a crash,
finds the old contents or the new ones and never a part. A failure removes the new file,
leaves `path` as it was and names `path`. Where the system has modes, the new file has the
permission bits (the low nine) of the one it replaces from the moment it exists, so replacing a
file only its owner may read keeps it so. It makes no missing directory (`make_dir`,
std.fs.7) and does not flush to the disk (`sync`, std.fs.38). It needs `fs` or `fs.write`.
*([ADR 1634](../decisions/1634-fs-write-atomic.md))*

```ail rules=std.fs.57
fn main() !
    dir := fs.make_temp_dir("atomic")?
    fs.write_atomic("{dir}/prefs.json", "\{\"a\":1}")?
    print(fs.read_text("{dir}/prefs.json")?)               # {"a":1}
    fs.remove("{dir}/prefs.json")?
    fs.remove(dir)?
```

**std.fs.35** — `temp_dir() str` returns the directory for temporary files: the
value of `TMPDIR` when it is set and not empty, else `TEMP` when it is set and
not empty, else `/tmp`. It does not check that the directory exists and never
fails. *(ADR 1059)*

**std.fs.37** — `make_temp_dir(prefix str) str ! IoError` creates a new empty
directory in `temp_dir()` and returns its path. Its name is `prefix` followed by
12 random lowercase hexadecimal digits. The directory is created exclusively:
a name already taken is never reused, and the call tries new digits until one is
free, so two callers never share a directory. Only the owner can read it where
the system has modes (`0700`). It fails as `make_dir` does when `temp_dir()`
can't be written (kind `permission`, `not_found`, ...), with the path it tried.
The caller removes the directory: there is no call that removes a tree, as
`remove` (std.fs.6) removes an empty directory only. *(ADR 1059)*

```ail norun rules=std.fs.35,std.fs.37
use std.fs

fn main() !
    dir := fs.make_temp_dir("ail-spec-")?
    other := fs.make_temp_dir("ail-spec-")?
    print(dir != other)                       # true: never shared
    print(dir.starts_with(fs.temp_dir()))     # true
    fs.write_text("{dir}/a.txt", "x")?
    print(fs.list_dir(dir)?)                  # [a.txt]
    fs.remove("{dir}/a.txt")?
    fs.remove(dir)?
    fs.remove(other)?
```

```ail norun rules=std.fs.23,std.fs.24,std.fs.25,std.fs.26,std.fs.27
use std.fs

fn main() !
    s := fs.scan("/Users/me/Library/Caches", true)?
    seen := fs.scan_count()                  # from another task, for a progress bar
    mut total := 0
    for e in s.entries
        if not e.is_dir and not e.is_link
            total += e.alloc
    v := fs.volume("/")?
    print("{total} of {v.total} bytes, {v.free} free, {s.skipped.len()} skipped, {seen.bytes} seen")
    head := fs.read_range("a.bin", 0, 4096)?
    fs.trash("old.bin")?
```

**std.fs.28** — `mode(path str) int ! IoError` returns the permission bits of
the file (0 to 4095, the low twelve bits of `st_mode`), links followed. On
Windows a read-only file is 292 (`0o444`) and any other file 438 (`0o666`).
*(ADR 0977)*

**std.fs.29** — `set_mode(path str, mode int) ! IoError` sets the permission
bits; a `mode` outside 0 to 4095 traps. On Windows only the owner's write bit
(128) acts: without it the file becomes read-only, with it that attribute is
cleared. *(ADR 0977)*

**std.fs.30** — `set_modified(path str, ms int) ! IoError` sets the
modification time to `ms` milliseconds since 1970-01-01T00:00:00Z, so that
`metadata(path).modified_ms` reads it back; the access time is unchanged.
*(ADR 0977)*

**std.fs.31** — `read_link(path str) str ! IoError` returns the text a symbolic
link holds, as it was written and not resolved. A path that is not a link
fails with kind `other`. On Windows the text has `\` where `/` was written,
and a junction (or a volume mounted in a directory) is read as a link too: its
target is the absolute path the system follows. Where a run is limited to some
paths, `read_link` needs the place of the link, not of its target.
*(ADR 0977)*

**std.fs.32** — `symlink(target str, path str) ! IoError` makes a symbolic link
at `path` holding `target` as written; `path` existing fails with kind
`exists`. On Windows it needs the privilege or developer mode and otherwise
fails with kind `permission`. *(ADR 0977)*

**std.fs.33** — `truncate(path str, len int) ! IoError` makes the file end at
byte `len`: bytes past it are dropped and a shorter file grows with zero
bytes. A negative `len` traps. *(ADR 0977)*

**std.fs.34** — `write_at(path str, offset int, data bytes) ! IoError` writes
`data` over the bytes of the file from `offset`, making the file when it is
missing and growing it with zero bytes when it is shorter than `offset`; the
rest of the file is unchanged. A negative `offset` traps. *(ADR 0977)*

**std.fs.38** — `sync(path str) ! IoError` asks the operating system to put the
file's data on the disk, so it survives a power failure: `fsync` on Linux,
`fcntl(F_FULLFSYNC)` on macOS (plain `fsync` there stops at the drive's cache),
`FlushFileBuffers` on Windows. The file must exist and be writable, and is not
changed. It does not sync the directory that holds the file, so a file made a
moment before may still be missing after a power failure. It needs `fs` or
`fs.write` ([18-effects](18-effects.md)). *(ADR 1098)*

```ail norun rules=std.fs.28,std.fs.29,std.fs.30,std.fs.31,std.fs.32,std.fs.33,std.fs.34,std.fs.38
use std.fs

fn main() !
    m := fs.mode("tool.sh")?
    fs.set_mode("tool.sh", m.bit_or(73))?
    fs.set_modified("tool.sh", 1700000000000)?
    fs.symlink("tool.sh", "run")?
    print(fs.read_link("run")?)
    fs.truncate("archive.bin", 1048576)?
    fs.write_at("out.bin", 4096, b"tail")?
    fs.sync("out.bin")?
```

**std.fs.39** — `watch(dir str) Channel[str] ! IoError` watches the directory
`dir` and everything below it, and the channel receives the path of each file
or directory that is made, written, removed, renamed (both names) or has its
attributes changed: `dir` as given, a trailing separator dropped, joined with
`/` and the path below it. Directories made later are watched too. Receiving
uses the ordinary channel methods (`recv`, `recv_for`, `try_recv`,
`task.select`) and, like a signal channel (std.os.1), needs no task. A path
MAY arrive more than once for one change, and a change that comes and goes
between two looks MAY arrive as one path, so a receiver reads the entry again
(`exists`, `metadata`) rather than counting values. `dir` missing fails with
kind `not_found`, and a path that is not a directory with `not_dir`. It uses
inotify on Linux, FSEvents on macOS and `ReadDirectoryChangesW` on Windows, and
needs `fs` or `fs.read` ([18-effects](18-effects.md)). *(ADR 1252)*

**std.fs.40** — When the system loses changes (its queue filled before the
program looked), the channel receives `dir` itself: the receiver looks at the
whole tree again. *(ADR 1252)*

**std.fs.41** — `ch.close()` stops watching and ends the channel: paths
already queued can still be received, then `recv` gives `none`. When `dir`
itself is removed or moved, the channel receives `dir` and ends the same way.
`ch.send(v)` on the channel has no effect. *(ADR 1252)*

```ail norun rules=std.fs.39,std.fs.40,std.fs.41
use std.fs

fn main() !
    changes := fs.watch("src")?
    for _ in 0..10
        p := changes.recv() else break
        if p == "src"
            print("look at everything again")
        elif fs.exists(p)
            print("changed: {p}")
        else
            print("removed: {p}")
    changes.close()
```

```ail rules=std.fs.20
use std.fs

fn main() !
    fs.write_text("fs_exists.txt", "x")?
    fs.make_dir("fs_exists.txt") else err
        print("{err.kind}")                  # exists
    fs.remove("fs_exists.txt")?
```

```ail norun rules=std.fs.21
use std.fs

fn main() !
    text := fs.read_text("/root/no-access.txt") else err
        print("{err.kind}")                  # permission, for a user without access
        ""
    print(text.len())
```

```ail norun rules=std.fs.22
use std.fs

fn main() !
    text := fs.read_text("fs_other.txt") else err
        print("{err.kind}")                  # other, for an OS failure outside the list
        ""
    print(text.len())
```

```ail rules=std.fs.15
use std.fs

fn main() !
    text := fs.read_text("fs_no_such_file.txt") else err
        print("{err.kind}")                  # not_found
        ""
    print(text.len())
```

```ail rules=std.fs.16
use std.fs

fn main() !
    text := fs.read_text(".") else err
        print("{err.kind}")                  # is_dir
        ""
    print(text.len())
```

```ail rules=std.fs.17
use std.fs

fn main() !
    fs.write_text("fs_plain.txt", "x")?
    names := fs.list_dir("fs_plain.txt") else err
        print("{err.kind}")                  # not_dir
        []
    print(names.len())
    fs.remove("fs_plain.txt")?
```

```ail rules=std.fs.18
use std.fs

fn main() !
    fs.make_dir("fs_full")?
    fs.write_text("fs_full/a.txt", "a")?
    fs.remove("fs_full") else err
        print("{err.kind}")                  # not_empty
    fs.remove("fs_full/a.txt")?
    fs.remove("fs_full")?
```

```ail rules=std.fs.19
use std.fs

fn main() !
    fs.write_bytes("fs_bytes.bin", b"\xff\xfe")?
    text := fs.read_text("fs_bytes.bin") else err
        print("{err.kind}")                  # invalid_utf8
        ""
    print(text.len())
    print(fs.read_bytes("fs_bytes.bin")?)
    fs.remove("fs_bytes.bin")?
```
```ail norun rules=std.fs.9
use std.fs

fn main() !
    for p in fs.glob("examples/*.ail")
        m := fs.metadata(p)?
        print("{p} {m.size}")
```

**std.fs.62** — On Windows a file or directory whose full path is longer than
the system's 260 characters works as a shorter one does in the calls of
`std.fs`: the path is made absolute and given the `\\?\` prefix (up to about
1,000 characters; a directory to be listed, about 400). Not yet covered:
`fs.watch`, `fs.trash`, a running program's file and the directory a program
starts in. *(ADR 1910)*

```ail rules=std.fs.62
use std.fs

fn main() ! fs.IoError
    mut dir := "long_paths"
    for i in 0..8
        dir = "{dir}/a_folder_with_a_rather_long_name_{i}"
    fs.make_dir(dir)?
    fs.write_text("{dir}/a.txt", "hello")?
    print(fs.read_text("{dir}/a.txt")?)  # hello
```

## Environment: `std.env`

**std.env.1** — `args() List[str]` returns the program's arguments: the
words after the program's file, so `ail run tool.ail a b` gives
`["a", "b"]`. *(ADR 0159)*

```ail rules=std.env.1
use std.env

fn main()
    print(env.args().len())
```

**std.env.2** — `get(name str) str?` returns an environment variable, or
`none` when it isn't set or isn't UTF-8. *(ADR 0157)*

```ail rules=std.env.2
use std.env

fn main()
    home := env.get("AIL_NO_SUCH_VAR_X") else "unset"
    print(home)
```

**std.env.3** — `cwd() str` returns the working directory. If it can't be
read, the program traps. *(ADR 0157)*

```ail rules=std.env.3
use std.env

fn main()
    print(env.cwd().len() > 0)
```

**std.env.4** — `program() str` returns the program's file path as it was
given to `ail run`. A program that this one starts has its own path, not that one. *(ADR 0159)*

```ail rules=std.env.4
use std.env

fn main()
    print(env.program().len() > 0)
```

**std.env.5** — `vars() Map[str, str]` returns the environment variables
whose names and values are UTF-8, in order of their names' bytes. On Windows, where names ignore case, they are ASCII capitals.
*(ADR 0282)*

```ail rules=std.env.5
use std.env

fn main()
    print(env.vars().len() > 0)
```

**std.env.6** — `home() str?` returns the user's home directory: `HOME`,
else `USERPROFILE` (Windows), or `none` when neither is set or one is
empty. *(ADR 0296)*

```ail rules=std.env.6
use std.env

fn main()
    h := env.home() else "none"
    print(h.len() > 0)
```

**std.env.7** — `set(name str, value str)` sets an environment variable of the
program itself. From then on `env.get`, `env.vars`, the std modules that read
the environment (`std.log`'s `LOG_LEVEL` and `LOG_FILE`, for example) and child
processes started later see the new value; a process already running does not.
On Windows a name matches whatever its case (`std.env.5`). A name that is empty
or holds `=` or a NUL byte, or a value that holds a NUL byte, traps. The change
is safe beside other tasks reading the environment: each reads either the old
environment or the new one. It needs the `env` capability, and a run policy
must cover `name` (`eff.allow.6`). *(ADR 1544)*

```ail rules=std.env.7
use std.env

fn main()
    env.set("AIL_SPEC_SET", "on")
    print(env.get("AIL_SPEC_SET") else "unset")   # on
```

**std.env.8** — `unset(name str)` removes an environment variable of the
program itself, with the same reach and the same safety as `std.env.7`.
Removing a variable that is not set does nothing. *(ADR 1544)*

```ail rules=std.env.8
use std.env

fn main()
    env.set("AIL_SPEC_UNSET", "on")
    env.unset("AIL_SPEC_UNSET")
    print(env.get("AIL_SPEC_UNSET") else "unset")   # unset
```

**std.env.9** — `executable() str?` returns the full path of the file the
system is running, whatever name or path started it, or `none` when the system
won't say. Under `ail run` it is the built program. Starting it runs another
copy of the program (`env.program()` is the path as it was given, which may be
a bare name found on `PATH`). It needs the `env` capability. *(ADR 1643)*

```ail rules=std.env.9
use std.env
use std.path

fn main()
    exe := env.executable() else "/"
    print(path.is_abs(exe))   # true
```

## Paths: `std.path`

**std.path.1** — `std.path` works on path text only: it never touches the
file system, so its functions have no effects (`eff.infer.4`), except `abs` and
`expand_home`, which read the environment (`std.path.8`, `std.path.14`).
*(ADR 0253, ADR 1216)*

**std.path.2** — A separator is `/`, and also `\` on Windows.
`dir(p str) str` is the text before the last separator: `.` when there is
none, and the separator itself for a path in the root (`dir("/x")` is `/`).
On Windows a drive's root keeps its separator (`dir("C:\x")` is `C:\`), and so
does a network share, `\\server\share\`, which is a root like a drive
(`dir("\\s\h\x")` is `\\s\h\`).
`base(p str) str` is the text after the last separator. *(ADR 0253, ADR 0504)*

**std.path.3** — `ext(p str) str` is the text after the last `.` of
`base(p)`, without the dot, and `""` when there is none or the only `.` is the
first character (`ext(".bashrc")` is `""`). *(ADR 0253)*

**std.path.4** — `join(a str, b str) str` is `b` when `b` starts with a
separator or `a` is empty; on Windows also when `b` starts with a drive and
a separator (`C:\`). Otherwise `a` and `b` with one `/` between.
*(ADR 0253, ADR 0504)*

**std.path.5** — `stem(p str) str` is `base(p)` without its extension: the
text before the last `.`, or all of `base(p)` when there is none or the only
`.` is the first character (`stem("a/archive.tar.gz")` is `archive.tar`).
*(ADR 0630)*

```ail rules=std.path.1,std.path.2,std.path.3,std.path.4,std.path.5
use std.path

fn main()
    print(path.dir("examples/logscan.ail"))    # examples
    print(path.base("examples/logscan.ail"))   # logscan.ail
    print(path.ext("archive.tar.gz"))          # gz
    print(path.join("examples", "data"))       # examples/data
    print(path.stem("archive.tar.gz"))         # archive.tar
```

**std.path.6** — `is_abs(p str) bool` is true when `p` starts with a separator;
on Windows also when it starts with a drive and a separator (`C:\`), and a
network share (`\\server\share`) is one. `""` and `C:x` are not absolute. *(ADR 1216)*

**std.path.7** — `clean(p str) str` is `p` read lexically: empty components and
`.` are dropped, and each `..` removes the component before it. A `..` with
nothing to remove is dropped in an absolute path and kept in a relative one;
the result is `.` for an empty relative path and the root for a bare root. The
text is rebuilt with `/` on every target (`join` does the same), after a root
`/` or, on Windows, `X:`, `X:/` or `//server/share/`. `clean` never looks at the file system, so
it doesn't resolve links. *(ADR 1216)*

**std.path.8** — `abs(p str) str` is `clean(p)` when `p` is absolute, else
`clean(join(env.cwd(), p))`. It has the `env` effect and, as `env.cwd`
(`std.env.3`), traps when the working directory can't be read. A Windows path
with a drive and no separator (`C:x`) is cleaned but not made absolute.
*(ADR 1216)*

**std.path.9** — `parts(p str) List[str]` is the root (`/`, or `C:/`, `C:`
and `//server/share/` on Windows) when there is one, then each non-empty component as written (`.`
and `..` stay). `parts("")` is empty. *(ADR 1216)*

**std.path.10** — `join_all(xs List[str]) str` is `join` over the elements
that are not empty, from the first; `join_all([])` is `""`. *(ADR 1216)*

**std.path.11** — `rel(base str, target str) str?` is the relative path that
leads from `base` to `target`, with both cleaned first (`.` when they are the
same). It is `none` when one is absolute and the other not, when the roots
differ (a Windows drive or share, compared without regard to case), and when `base`
needs a `..` it can't resolve (`rel("../a", "b")`). Components compare by
bytes. *(ADR 1216)*

**std.path.12** — `with_ext(p str, ext str) str` replaces the extension of
`base(p)` (`std.path.3`) with `ext`; a leading `.` of `ext` is ignored, and an
empty `ext` removes the extension. A path whose base name is empty (`a/`, `""`)
is returned as it is. `split_ext(p str) (str, str)` is `p` without the dot and
extension of its base name, and `ext(p)`; `("a/b.tar", "gz")` for `a/b.tar.gz`,
`(".bashrc", "")` for `.bashrc`. The pair doesn't tell `x.` from `x`: both give
an empty extension. *(ADR 1216)*

**std.path.13** — `match(pattern str, p str) bool` is true when the whole of
`p` matches `pattern`, component by component, with the rules of `fs.glob`
(`std.fs.9`) and nothing read from disk. In a component `*` is any run of
characters, `?` one character, and `[abc]`, `[a-z]` and `[!abc]` (also `[^abc]`)
one ASCII byte from or outside the class (`]` first is a member; a `[` with no
closing `]` is an ordinary character); a name that starts with `.` matches only
a pattern component that starts with `.`. A component `**` stands for any number of
directories, and never crosses a name that starts with `.`; at the end of the
pattern it needs at least one name. Both texts need the same root (std.path.11). `fs.glob`
has no classes: a `[` there is an ordinary character. *(ADR 1216)*

**std.path.14** — `expand_home(p str) str` is `p` with a leading `~` or `~/`
replaced by `env.home()`; any other text (`~bob/x`, `a/~`), or no home
directory, gives `p` unchanged. It has the `env` effect. *(ADR 1216)*

```ail rules=std.path.6,std.path.7,std.path.8,std.path.9,std.path.10,std.path.11,std.path.12,std.path.13,std.path.14
use std.path

fn main()
    print(path.is_abs("/etc"))                          # true
    print(path.clean("a/b/../c/./d"))                   # a/c/d
    print(path.is_abs(path.abs("src/../lib")))          # true
    print(path.parts("/usr/bin/ail"))                   # ["/", "usr", "bin", "ail"]
    print(path.join_all(["a", "", "b"]))                # a/b
    r := path.rel("/a/b", "/a/c/d") else "none"
    print(r)                                            # ../c/d
    print(path.with_ext("notes.txt", "md"))             # notes.md
    stem, ext := path.split_ext("a/archive.tar.gz")
    print("{stem} {ext}")                               # a/archive.tar gz
    print(path.match("src/**/*.ail", "src/x/y.ail"))    # true
    print(path.expand_home("a/~"))                      # a/~
```

## Hashing: `std.hash`

**std.hash.1** — `std.hash` works on values only, so its functions have no
effects (`eff.infer.4`). Each data argument is `bytes` or `str`; a `str` is
hashed as its UTF-8 bytes (`type.bytes.10`). *(ADR 0442)*

**std.hash.2** — `sha256(s str) str`, `sha384(s str) str` and
`sha512(s str) str` return the digest of FIPS 180-4 as lower-case hex.
`hmac_sha256(key str, s str) str` returns the HMAC of RFC 2104 and RFC 4231
as lower-case hex. *(ADR 0442)*

**std.hash.3** — `crc32(s str) int` returns the CRC-32 of RFC 1952
(polynomial 0xEDB88320) as an `int` from 0 to 2^32 - 1. *(ADR 0445)*

**std.hash.4** — `hash64(s str) int` is a fast 64-bit hash for tables and
checksums, not for security. Its value for a given input is the same on
every platform and version, and may be any `int`. *(ADR 0444)*

**std.hash.5** — `hmac_sha384(key str, s str) str` and
`hmac_sha512(key str, s str) str` return the HMAC of RFC 2104 and RFC 4231
(128-byte blocks) as lower-case hex, 96 and 128 digits. A key longer than the
block is hashed first. They have no effects. *(ADR 0959)*

**std.hash.6** — `sha3_256(s str) str` and `sha3_512(s str) str` (FIPS 202)
return the digest as lower-case hex (64 and 128 digits). `sha1_legacy(s str) str`
(FIPS 180-4) and `md5_legacy(s str) str` (RFC 1321) return 40 and 32 digits.
**SHA-1 and MD5 are broken against collisions and are not for security**: never
for signatures, certificates, password storage or integrity against an attacker.
They exist for file formats and protocols that require them (git objects, ETags,
legacy checksums), and the `_legacy` suffix is the only way to name them. They
have no effects. *(ADR 0959)*

**std.hash.7** — `sha256_bytes(s str) bytes` and the `_bytes` form of every other digest function return the raw
digest as `bytes` instead of hex: `sha384_bytes`, `sha512_bytes`,
`sha3_256_bytes`, `sha3_512_bytes`, `sha1_legacy_bytes`, `md5_legacy_bytes`,
`hmac_sha256_bytes`, `hmac_sha384_bytes` and `hmac_sha512_bytes` (32, 48, 64, 32,
64, 20, 16, 32, 48 and 64 bytes). They take the arguments of the hex forms
(std.hash.1) and have no effects. Use them to chain digests and to build UUID v5,
Base58Check and JWT signatures without a hex round trip. *(ADR 1244)*

```ail
use std.hash

fn main()
    print(hash.sha256("abc"))    # ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
    print(hash.crc32("123456789"))   # 3421780262
```

## Compression: `std.compress`

**std.compress.1** — `deflate(data bytes) bytes` and `gzip(data bytes) bytes`
compress `data` (a `str` is also accepted, as its UTF-8 bytes) at a fixed
level (6) into a raw DEFLATE stream (RFC 1951) and a gzip stream (RFC 1952).
They never fail, and the same input gives the same output on every platform.
They have no effects.

**std.compress.2** — `inflate(data bytes) bytes ! compress.CompressError`
and `gunzip(data bytes) bytes ! compress.CompressError` reverse them; use
`.to_str()` (`type.bytes.8`) when the result is text.
`CompressError { kind compress.CompressKind, message str }`; the kind is
`Corrupt` (malformed data, including trailing bytes after a DEFLATE stream),
`Checksum` (gzip CRC-32 or size mismatch), `TooBig` (std.compress.4),
`UnsafePath`, `Unsupported`, or, for file functions, an I/O kind of
`std.err.1` (`NotFound` to `InvalidUtf8`, and `Other`). *(ADR 0443,
ADR 1068)*

**std.compress.3** — `gunzip` accepts the optional header fields of
RFC 1952 and several members in a row, and checks every member's CRC-32 and
size. `gzip` writes no timestamp or name. *(ADR 0445)*

**std.compress.4** — A decompression whose output would pass 2^30 bytes
fails with kind `too_big` before it allocates more.
`inflate_max(data bytes, max int)` is `inflate` with a limit of `max` bytes in
place of 2^30 (a `max` below 0 is 0, one above 2^30 is 2^30). *(ADR 0445, ADR 1292)*

**std.compress.5** — `gzip_file(src str, dst str)`,
`gunzip_file(src str, dst str)`, `zip_dir(dir str, dst str)` and
`unzip(archive str, dir str)` return `Unit ! compress.CompressError` and
have the effects `fs` and `io`. `zip_dir` stores every file under `dir`
(symbolic links skipped) with `/`-separated relative names sorted by name,
a fixed 1980-01-01 timestamp, and each file stored or deflated, whichever is
smaller; an empty directory is an entry ending in `/`. The archive is
deterministic. No zip64: more than 65535 files or any size over 4 GiB fails
with `too_big`. `unzip` creates `dir`, checks every CRC-32, and fails with
`unsafe_path`, before writing anything, when any name is absolute, has a
`..`, `.` or empty component, or contains `\`, `:` or a NUL, or when an
entry's path in `dir`, or a directory on the way to it, is a symbolic link
already there (on Windows a junction too), so nothing is written where a
link points. Encrypted
entries and methods other than store and deflate fail with `unsupported`, and
entries that hold more data together than the archive has bytes (so some
share it) with `corrupt` (ADR 1706). *(ADR 0446)*

**std.compress.7** — `zlib(data bytes) bytes` and
`unzlib(data bytes) bytes ! compress.CompressError` use the zlib wrapper of
RFC 1950 (header `78 9c`, DEFLATE, big-endian Adler-32), as PDF Flate
streams and PNG do. `unzlib` fails with `checksum` on an Adler-32 mismatch
and `unsupported` for a preset dictionary. *(ADR 0443)*

**std.compress.8** — `gunzip` of bytes without the gzip magic `1f 8b` fails
with kind `corrupt` and message `not gzip data`; other malformed input fails
with `corrupt` and a message that names the defect. *(ADR 0443)*

```ail rules=std.compress.8
use std.compress

fn main()
    data := compress.gunzip(b"not gzip at all") else err
        print("{err.kind}: {err.message}")   # corrupt: not gzip data
        b""
    print(data.len())
```
**std.compress.9** — DEFLATE failures: `inflate` (and the DEFLATE part of
`gunzip`, `unzlib` and `unzip`) fails with kind `corrupt` and exactly one of
these messages: `unexpected end of compressed data`, `invalid block type`,
`stored block length check failed`, `too many length or distance codes`,
`over-subscribed Huffman code`, `invalid Huffman code`, `repeat with no
previous length`, `code length repeat overruns the table`, `block has no
end-of-block code`, `invalid length symbol`, `invalid distance symbol`,
`distance reaches before the start of the output`, or `extra bytes after the
end of the compressed data`. *(ADR 0784)*

```ail rules=std.compress.9
use std.compress

fn main()
    a := compress.inflate(b"\x07") else err
        print("{err.kind}: {err.message}")   # corrupt: invalid block type
        b""
    b := compress.inflate(b"\x01") else err
        print("{err.kind}: {err.message}")   # corrupt: unexpected end of compressed data
        b""
    print(a.len() + b.len())
```

**std.compress.10** — Wrapper failures: besides `std.compress.8`, `gunzip`
fails with `corrupt` and `unknown gzip compression method`, `reserved gzip
flags set`, `truncated gzip header` or `truncated gzip trailer`, and with
`checksum` and `gzip CRC-32 mismatch` or `gzip size mismatch`. `unzlib`
fails with `corrupt` and `not zlib data` or `truncated zlib trailer`, with
`checksum` and `zlib Adler-32 mismatch`, and with `unsupported` and `zlib
preset dictionaries are not supported`. *(ADR 0784)*

```ail rules=std.compress.10
use std.compress

fn main()
    z := compress.unzlib(b"x\x9c\x03\x00\x00\x00\x00\x02") else err
        print("{err.kind}: {err.message}")   # checksum: zlib Adler-32 mismatch
        b""
    print(z.len())
```

**std.compress.11** — Zip failures: `unzip` fails with `corrupt` and `not a
zip archive`, `truncated zip data`, `bad zip central directory`, `bad zip
local header` or `zip name is not UTF-8`; with `unsafe_path` and `unsafe
name in archive: NAME` or `a link is on the path of NAME`
(`std.compress.5`); with `unsupported` and
`encrypted zip entries are not supported` or `zip method N is not
supported`; with `checksum` and `zip CRC-32 or size mismatch in NAME`; and
with `too_big` and `output exceeds the size limit`, `archive expands past
the size limit`, `more than 65535 files; zip64 is not supported` or `over 4
GiB; zip64 is not supported` (`std.compress.4`). *(ADR 0784)*

```ail norun rules=std.compress.11
use std.compress

fn main()
    compress.unzip("notes.txt", "out") else err
        print("{err.kind}: {err.message}")   # corrupt: not a zip archive
```

**std.compress.12** — `unbrotli(data bytes) bytes ! compress.CompressError`
decodes a Brotli stream (RFC 7932), as servers send for `Content-Encoding:
br`: every meta-block kind, the static dictionary with its 121 word
transforms, and windows of 10 to 24 bits. Details: [below](#more-on-stdcompress12). *(ADR 1241)*

```ail rules=std.compress.12
use std.compress

fn main() !
    print(compress.unbrotli(b"\x0b\x02\x80hello\x03")?.to_str() else "binary")   # hello
```

**std.compress.13** — Brotli failures: `unbrotli` fails with `unsupported`
and `large-window Brotli is not supported` for a large-window stream, and
otherwise with `corrupt` and exactly one of these messages: `unexpected end
of compressed data`, `padding bits are not zero`, `reserved bit is set`,
`metadata length has a zero top byte`, `meta-block length has a zero top
nibble`, `empty prefix code`, `over-subscribed prefix code`, `incomplete
prefix code`, `invalid prefix code`, `prefix code symbol out of range`,
`repeated symbol in a simple prefix code`, `invalid code length code`,
`code length repeat overruns the alphabet`, `invalid code lengths`,
`context map repeat overruns the map`, `insert length passes the
meta-block`, `copy length passes the meta-block`, `invalid distance`,
`invalid dictionary reference`, `invalid dictionary transform`, `the static
dictionary does not inflate`, or `extra bytes after the end of the
compressed data`. *(ADR 1241)*

```ail rules=std.compress.13
use std.compress

fn main()
    a := compress.unbrotli(b"\x06\x00") else err
        print("{err.kind}: {err.message}")   # corrupt: extra bytes after the end of the compressed data
        b""
    print(a.len())
```

**std.compress.14** — `unzstd(data bytes) bytes ! compress.CompressError`
decodes Zstandard (RFC 8878): every frame in a row, each frame's output
appended, skippable frames passed over, and each frame's content size and
content checksum (XXH64) checked when present. Details: [below](#more-on-stdcompress14). *(ADR 1240)*
```ail rules=std.compress.14
use std.compress

fn main()
    z := b"\x28\xb5\x2f\xfd\x20\x05\x29\x00\x00\x68\x65\x6c\x6c\x6f"
    print(compress.unzstd(z) else b"")         # b"hello"
    bad := compress.unzstd(b"plain") else err
        print(err.message)                     # not zstd data
        b""
    print(bad.len())                           # 0
```

**std.compress.15** — `zstd(data bytes, level int = 3) bytes` writes one Zstandard frame
(RFC 8878) holding `data` (a `str` is also accepted, as its UTF-8 bytes), compressed at `level` 1 (fastest) to 9 (smallest); 0 or out of range is 3. Details: [below](#more-on-stdcompress15). *(ADRs 1274, 1303)*
```ail rules=std.compress.15
use std.compress

fn main()
    z := compress.zstd("abc")
    print(z.len())   # 12
```

**std.compress.16** — `brotli(data bytes, level int = 3) bytes` writes one Brotli stream
(RFC 7932) holding `data`, compressed at the same levels as `zstd`, with a 1 MiB window. Details: [below](#more-on-stdcompress16). *(ADRs 1274, 1303)*
```ail rules=std.compress.16
use std.compress

fn main()
    z := compress.brotli("abc")
    print(z.len())   # 7
```

**std.compress.17** — `deflate_flush(data bytes, history bytes) bytes` (either may be a `str`) compresses `data` as the next piece of a DEFLATE stream that is not finished: the blocks are not final and a sync flush (RFC 1951; an empty stored block, so the output ends with `00 00 ff ff` and on a byte boundary) follows them. Details: [below](#more-on-stdcompress17). *(ADR 1292)*

```ail rules=std.compress.17
use std.compress

fn main() !
    first := compress.deflate_flush("hello hello hello ", b"")
    second := compress.deflate_flush("hello hello hello ", b"hello hello hello ")
    print(first.hex().ends_with("0000ffff"))           # true
    print(second.len() < first.len())                  # true: it matches the first message
    print(compress.inflate(first + second + b"\x03\x00")?.text())   # hello hello hello hello hello hello 
```

**std.compress.18** — `inflate_lenient(data bytes) bytes ! compress.CompressError` and
`unzlib_lenient(data bytes) bytes ! compress.CompressError` read the DEFLATE stream as `inflate` and `unzlib` do but stop
after its final block and ignore every byte that follows. `unzlib_lenient` checks the two header bytes (as
`std.compress.10`) and ignores the Adler-32, so a wrong, missing or truncated trailer and padding after it are not
errors. A malformed or cut-off DEFLATE stream still fails with `std.compress.9`. They are for data from the web, which
decoders such as browsers read this way. *(ADR 1406)*

```ail rules=std.compress.18
use std.compress

fn main() !
    z := compress.zlib("abc abc abc")
    bad := z[..z.len() - 1] + b"\x00junk"
    print(compress.unzlib_lenient(bad)?.text())   # abc abc abc
```

**std.compress.6** — Output is read by the system `gzip` and `unzip` and
their output is read back; the project's tests check this when the tools
exist and say so when they don't. *(ADR 0445)*

```ail
use std.compress

fn main() !
    z := compress.gzip("abc abc abc abc")
    print(compress.gunzip(z)?.to_str() else "binary")
```

## Cryptography: `std.crypto`

**std.crypto.1** — `ct_eq(a bytes, b bytes) bool` is true when the two byte
strings are equal. Its running time depends on the lengths only, never on where
the bytes differ, so a program compares MACs, tags and password hashes with it
and never with `==`. It has no effects. *(ADR 0959)*

**std.crypto.2** — `random_bytes(n int) bytes` returns `n` bytes (0 to
1073741824) from the operating system's generator (`/dev/urandom`, or
ProcessPrng on Windows). It never uses the `std.random` generator, so `seed`
and `--seed` do not affect it. When the system has no source it stops the
program with a trap, never falling back to a weaker one. An `n` outside the
range traps. It has the effect `random`. *(ADR 0959)*

**std.crypto.3** — `hkdf_sha256(ikm bytes, salt bytes, info bytes, len int)
bytes` is HKDF (RFC 5869) with HMAC-SHA-256: `len` bytes, 0 to 8160. An empty
`salt` stands for 32 zero bytes. A `len` outside the range traps. It has no
effects. *(ADR 0959)*

**std.crypto.4** — `pbkdf2_sha256(password bytes, salt bytes, iterations int,
len int) bytes` is PBKDF2 (RFC 8018) with HMAC-SHA-256. `iterations` is at
least 1 and `len` is 0 to 1048576, or it traps. It has no effects, and a call
with a large `iterations` is slow by design. *(ADR 0959)*

```ail rules=std.crypto.1,std.crypto.2,std.crypto.3,std.crypto.4
use std.crypto

fn main()
    print(crypto.ct_eq(b"abc", b"abc"))                         # true
    print(crypto.random_bytes(16).len())                        # 16
    print(crypto.hkdf_sha256(b"key", b"salt", b"info", 8).len())   # 8
    print(crypto.pbkdf2_sha256(b"password", b"salt", 1, 32).hex())
    # 120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b
```

The signing and key-agreement calls below (std.crypto.5-8) are written for
AIL and have had no independent audit. Their secret paths have no branch or
table index that depends on a secret, and they pass the RFC test vectors, but
a program that needs audited cryptography should not rely on them yet.
*(ADR 1236)*

**std.crypto.5** — `ed25519_public(seed bytes) bytes`, `ed25519_sign(seed bytes,
msg bytes) bytes` and `ed25519_verify(public bytes, msg bytes, sig bytes) bool`:
Ed25519 (RFC 8032). `ed25519_public` is the 32-byte public key of a 32-byte
seed; a new seed is `crypto.random_bytes(32)`, and the seed is the secret key.
`ed25519_sign` is the 64-byte signature, the same for the same seed and
message. `ed25519_verify` is true only for a valid signature: a key or signature of the
wrong length, a key that encodes no point or does not encode it canonically,
and a signature whose S is not below the group order are all `false`. A seed
that is not 32 bytes traps. They have no effects. *(ADR 1236)*

**std.crypto.6** — `x25519(secret bytes, peer bytes) bytes?` and
`x25519_public(secret bytes) bytes`: X25519 (RFC 7748). `x25519_public` is the
32-byte public key of a 32-byte secret (from `crypto.random_bytes(32)`).
`x25519` is the 32-byte shared secret with
the peer's public key, or `none` when `peer` is not 32 bytes or the result is
all zero (a low-order peer key, RFC 7748 section 6.1). Pass the shared secret
through `hkdf_sha256` before using it as a key. A secret that is not 32 bytes
traps. They have no effects. *(ADR 1236)*

**std.crypto.7** — `p256_secret() bytes` and `p256_public(secret bytes) bytes`:
P-256 keys (SEC 1). `p256_secret` is a new 32-byte secret key from the system
generator, with the effect `random`. `p256_public` is its 65-byte public key `04 || x || y`,
with no effects. A secret that is not 32 bytes, or whose big-endian value is
not from 1 to the group order minus 1, traps. *(ADR 1236)*

**std.crypto.8** — `ecdsa_p256_sign(secret bytes, msg bytes) bytes` and
`ecdsa_p256_verify(public bytes, msg bytes, sig bytes) bool`: ECDSA P-256 with
SHA-256 (FIPS 186-4). `ecdsa_p256_sign` hashes `msg` with SHA-256
and returns the 64-byte signature `r || s` (each 32 bytes, big-endian). The
nonce is derived from the key and the hash (RFC 6979), so the signature is
the same for the same key and message and needs no random source.
`ecdsa_p256_verify` is true only for a valid signature by the 65-byte public key; a malformed key or signature is
`false`. A secret as in std.crypto.7 traps. They have no effects.
*(ADR 1236)*

**std.crypto.11** — `p256_ecdh(secret bytes, peer bytes) bytes?`: P-256 key
agreement (ECDH, SEC 1 section 3.3.1), the 32-byte shared secret (the
x coordinate of the product point) of a secret as in std.crypto.7 and the
peer's 65-byte public key, or `none` when `peer` is not 65 bytes, does not
start with `04`, has a coordinate that is not below the field prime, or is not
on the curve. Pass the shared secret through `hkdf_sha256` before using it
as a key. A secret as in std.crypto.7 traps. It has no effects. Unaudited.
*(ADR 1236)*

```ail rules=std.crypto.5,std.crypto.6,std.crypto.7,std.crypto.8,std.crypto.11
use std.crypto

fn main()
    seed := crypto.random_bytes(32)
    pk := crypto.ed25519_public(seed)
    sig := crypto.ed25519_sign(seed, b"hello")
    print(crypto.ed25519_verify(pk, b"hello", sig))             # true
    a := crypto.random_bytes(32)
    b := crypto.random_bytes(32)
    ab := crypto.x25519(a, crypto.x25519_public(b)) else b""
    ba := crypto.x25519(b, crypto.x25519_public(a)) else b"x"
    print(crypto.ct_eq(ab, ba))                                   # true
    key := crypto.p256_secret()
    signed := crypto.ecdsa_p256_sign(key, b"hello")
    print(crypto.ecdsa_p256_verify(crypto.p256_public(key), b"hello", signed))   # true
    other := crypto.p256_secret()
    k1 := crypto.p256_ecdh(key, crypto.p256_public(other)) else b""
    k2 := crypto.p256_ecdh(other, crypto.p256_public(key)) else b"x"
    print(crypto.ct_eq(k1, k2))                                   # true
```

**std.crypto.9** — `seal(key bytes, plaintext bytes, aad bytes) bytes`
encrypts and authenticates `plaintext` with ChaCha20-Poly1305 (RFC 8439)
under the 32-byte `key`, and `seal_aes_gcm` does the same with AES-256-GCM
(NIST SP 800-38D). Each call takes a fresh 12-byte nonce from the system
generator (std.crypto.2), so the program never chooses or reuses one. The
result is the nonce, the ciphertext and the 16-byte tag: 28 bytes longer than
`plaintext`. `aad` is authenticated but not encrypted and not part of the
result (`b""` for none); `open` needs the same `aad`. A key that is not 32
bytes, or a `plaintext` over 68719476704 bytes, traps. A key comes from
`random_bytes(32)` or `hkdf_sha256`. Random nonces keep one key safe for about
2^32 messages. It has the effect `random`. **The code is unaudited**: it is the
TLS client's, checked against published vectors, with no third-party review
([crypto assurance](../design/crypto-assurance.md)). *(ADR 1238)*

**std.crypto.10** — `open(key bytes, sealed bytes, aad bytes) bytes?` gives
the plaintext of a `seal` result, and `open_aes_gcm` of a `seal_aes_gcm`
result. It gives `none` when `sealed` is shorter than 28 bytes, or when the key,
the `aad` or any byte of `sealed` differs from the sealing: it checks the tag in
constant time before it decrypts, and it never says which part failed. A key
that is not 32 bytes traps. It has no effects. Unaudited, as std.crypto.9.
*(ADR 1238)*

```ail rules=std.crypto.9,std.crypto.10
use std.crypto

fn main()
    key := crypto.random_bytes(32)
    sealed := crypto.seal(key, b"meet at noon", b"msg-1")
    print(sealed.len())                                         # 40
    plain := crypto.open(key, sealed, b"msg-1") else b""
    print(plain.to_str() else "")                               # meet at noon
    print(crypto.open(key, sealed, b"msg-2") == none)           # true
    g := crypto.seal_aes_gcm(key, b"meet at noon", b"")
    print(crypto.open_aes_gcm(key, g, b"") != none)             # true
```

**std.crypto.12** — `aead_seal(suite str, key bytes, nonce bytes, plaintext bytes, aad bytes) bytes` encrypts with the caller's 12-byte `nonce` and gives the ciphertext and the 16-byte tag, nothing else; `aead_open(suite, key, nonce, sealed, aad) bytes?` reverses it. `suite` names the AEAD as TLS 1.3 does: `"TLS_AES_128_GCM_SHA256"` (a 16-byte key), `"TLS_AES_256_GCM_SHA384"` or `"TLS_CHACHA20_POLY1305_SHA256"` (32-byte keys). `aead_open` gives `none` when `sealed` is shorter than 16 bytes or its tag doesn't match, checking the tag in constant time before it decrypts. Another suite name, a key of the wrong length, a nonce that is not 12 bytes or a plaintext over 68719476704 bytes traps. This is the AEAD of QUIC and TLS records (RFC 9001 section 5.3), where the nonce is the IV xored with the packet number: **a nonce must never repeat under one key**, which `seal` (std.crypto.9) makes impossible and this does not. No effects; unaudited, as std.crypto.9. *(ADR 1504)*

**std.crypto.13** — `hp_mask(suite str, key bytes, sample bytes) bytes` is the five-byte QUIC header protection mask of RFC 9001 section 5.4 for the 16-byte `sample`. It is the first five bytes of AES-128 or AES-256 of the sample as one block, or for `"TLS_CHACHA20_POLY1305_SHA256"` five bytes of ChaCha20 key stream with the sample's first four bytes (little-endian) as the block counter and its other twelve as the nonce. Suites, key lengths and traps are as std.crypto.12's; a sample that is not 16 bytes traps. `quic_seal(suite str, key bytes, hp_key bytes, nonce bytes, head bytes, pn_len int, parts List[bytes]) bytes` makes a whole protected packet with both steps: `head`, whose last `pn_len` bytes are the packet number, then `parts`, one after another, sealed as by `aead_seal` with `head` as the associated data, then the mask on the packet number and on the low bits of the first byte (four when its top bit is set, a long header; else five). It gives what `aead_seal`, `hp_mask` and the xor give, with one copy of the parts. A `pn_len` outside 1 to 4, a `head` with nothing before the packet number, or parts of fewer than `4 - pn_len` bytes together (the sample would pass the packet's end) traps. No effects. *(ADR 1504, amendment 2026-12-26)*

**std.crypto.14** — `hkdf_extract(hash str, salt bytes, ikm bytes) bytes` is HKDF-Extract (RFC 5869), as long as the hash. `hkdf_expand_label(hash str, secret bytes, label str, context bytes, length int) bytes` is TLS 1.3's HKDF-Expand-Label (RFC 8446 section 7.1), which puts `"tls13 "` before `label`; `hash` is `"sha256"` or `"sha384"`; an empty `salt` is a hash length of zeros, and another hash name, a `secret` that is not a hash length, a `label` over 249 bytes, a `context` over 255 bytes or a `length` outside 0 to 255 hash lengths traps. QUIC derives its keys with labels `"quic key"`, `"quic iv"`, `"quic hp"` and `"quic ku"`. No effects. *(ADR 1504)*

**std.crypto.15** — `aead_key(suite str, key bytes) bytes` prepares `key` for many calls: `aead_seal`, `aead_open` and `hp_mask` take the result where they take a key, with the same suite, and give the same results without expanding the AES key again. Prepare a key once when it is derived, and keep the prepared one. Its content is not specified, may differ between machines and runs, and must not be stored or sent; for `"TLS_CHACHA20_POLY1305_SHA256"`, which has no key schedule, it is the key. Suites, key lengths and their traps are as std.crypto.12's; a prepared key passed with another suite, or one this run did not make, traps when the runtime can tell. It is as secret as the key: like every `bytes` value it is freed by the collector some time after its last use and is not overwritten first. No effects; unaudited. *(ADR 1672)*

```ail rules=std.crypto.12,std.crypto.13,std.crypto.14,std.crypto.15
use std.crypto

fn main()
    # RFC 9001 appendix A.1: the client's Initial keys for connection ID 8394c8f03e515708.
    salt := bytes.from_hex("38762cf7f55934b34d179ae6a4c80cadccbb7f0a") else b""
    initial := crypto.hkdf_extract("sha256", salt, bytes.from_hex("8394c8f03e515708") else b"")
    secret := crypto.hkdf_expand_label("sha256", initial, "client in", b"", 32)
    key := crypto.hkdf_expand_label("sha256", secret, "quic key", b"", 16)
    print(key.hex())                                       # 1f369613dd76d5467730efcbe3b1a22d
    hp := crypto.hkdf_expand_label("sha256", secret, "quic hp", b"", 16)
    sample := bytes.from_hex("d1b1c98dd7689fb8ec11d242b123dc9b") else b""
    print(crypto.hp_mask("TLS_AES_128_GCM_SHA256", hp, sample).hex())   # 437b9aec36
    nonce := bytes.from_hex("fa044b2f42a3fd3b46fb255e") else b""
    sealed := crypto.aead_seal("TLS_AES_128_GCM_SHA256", key, nonce, b"ping", b"header")
    back := crypto.aead_open("TLS_AES_128_GCM_SHA256", key, nonce, sealed, b"header") else b""
    print(back.to_str() else "")                          # ping
    # A short header packet: its first byte, no connection ID, packet number 2 in 4 bytes.
    head := bytes.from_hex("4300000002") else b""
    packet := crypto.quic_seal("TLS_AES_128_GCM_SHA256", key, hp, nonce, head, 4, [b"pi", b"ng"])
    print(packet.len())                                    # 25
    # A connection prepares its key once and uses it for every packet.
    ready := crypto.aead_key("TLS_AES_128_GCM_SHA256", key)
    print(crypto.aead_seal("TLS_AES_128_GCM_SHA256", ready, nonce, b"ping", b"header") == sealed)   # true
```

## Standard input and output: `std.io`

**std.io.1** — `read_line() str?` reads one line from standard input,
without its line ending (`\n` or `\r\n`), or returns `none` at the end of
input. Bytes that aren't UTF-8 become U+FFFD. Tasks that read standard input at once each get whole lines, and each line goes to one of them. *(ADR 0157)*

```ail rules=std.io.1
use std.io

fn main()
    line := io.read_line() else "eof"
    print(line)
```

**std.io.2** — `read_all() str` reads the rest of standard input.
*(ADR 0157)*

```ail rules=std.io.2
use std.io

fn main()
    print(io.read_all().len())
```

**std.io.3** — `eprint(value)` writes the value's text form and a newline to
standard error, as `print` does to standard output (`mod.main.3`). Output
already printed reaches standard output first. *(ADR 0157)*

```ail rules=std.io.3
use std.io

fn main()
    io.eprint("note")
    print("done")
```

**std.io.4** — `exit(code int)` ends the program with exit status `code`,
after writing any pending standard output. It never returns, so the code
after it is unreachable (ADR 0139). A status outside 0 to 255 traps.
*(ADR 0157)*

```ail norun rules=std.io.4
use std.io

fn main()
    print("bye")
    io.exit(3)
```

**std.io.5** — `read_bytes() bytes` reads the rest of standard input as
`bytes`, without decoding it. *(ADR 0415)*

```ail rules=std.io.5
use std.io

fn main()
    print(io.read_bytes().len())
```

**std.io.6** — `write_bytes(data bytes)` writes the bytes of `data` to
standard output, undecoded and with no newline added, and on Windows too with no `\n` to
`\r\n` translation. Output from `print` and
`write_bytes` reaches standard output in the order the calls ran; `exit`
flushes it (`std.io.4`). `io.read_bytes` (`std.io.5`) is the matching read, so
a filter reads all of standard input as bytes and writes bytes back. *(ADR 1007)*

```ail rules=std.io.6
use std.io

fn main()
    io.write_bytes(b"he")
    io.write_bytes(b"llo\n")
    print("mid")
```

**std.io.7** — `read_exact(n int) bytes?` reads exactly `n` bytes of standard
input, undecoded, through the buffer `read_line`, `read_all` and `read_bytes`
share, so the calls mix in order. It returns `none` when the input ends before
`n` bytes; the bytes read are consumed. `n` of `0` returns empty bytes. A
negative `n`, or one above 1073741824, traps. A protocol that frames messages
by length (`Content-Length: N`) reads each body with it. *(ADR 1071)*

```ail rules=std.io.7
use std.io

fn main()
    body := io.read_exact(4) else b""
    print(body.len())
```

**std.io.8** — `input_ready(ms int) bool` says whether a read of standard input would not
wait: input is already buffered, or standard input becomes readable (or reaches its end)
within `ms` milliseconds. `0` only looks. It reads nothing, so a program with one thread can
interleave work and input: `while not io.input_ready(0)` do a slice of work, then
`io.read_line()`. A negative `ms` traps. While it waits the thread is parked for the collector
(native-abi.md §10: another thread's collection does not wait for it). On Windows a console
counts as ready on any input event. *(#1798)*

```ail rules=std.io.8
use std.io

fn main()
    if io.input_ready(0)
        print(io.read_line() else "")
    else
        print("no input yet")
```

**std.io.9** — `redirect_stderr(path str, append bool) ! fs.IoError` reopens standard error on the file
`path`. The file is created if missing, added to when `append` is true and emptied first when it is false, and from then on
`io.eprint`, `std.log` and the runtime's trap reports write to the file, and a process started later
inherits it; output buffered before the call goes to the old standard error. A second call reopens (after a
log rotation, for example) and closes the previous file. A file that can't be opened leaves standard error
as it was and fails with its `fs.IoError`. On Linux and macOS the file becomes descriptor 2; on Windows it
becomes the standard error handle. *(ADR 1502)*

```ail rules=std.io.9
use std.io
use std.fs

fn main() ! fs.IoError
    log := "{fs.temp_dir()}/error.log"
    io.redirect_stderr(log, false)?
    io.eprint("worker 3 restarted")
    print(fs.read_text(log)?.trim())
```

**std.io.10** — `flush()` writes out what `print` and `write_bytes` have written so far. Standard output that is a
terminal is written line by line; a pipe or a file is buffered, so a program that reports progress to the program
reading its pipe calls `io.flush()` after a line that must arrive before a long computation. *(ADR 1698)*

```ail rules=std.io.10
use std.io

fn main()
    print("step 1 of 2")
    io.flush()
    mut n := 0
    for i in 0..1000
        n += i
    print("done {n}")
```

**std.io.11** — Buffered standard output is also written out before a thread waits for something outside the program:
`time.sleep_ms`, a child process, a network connection or a read of standard input that is not ready. Waiting for
another task (a channel, `t.wait()`, a mutex) does not write it out; `io.flush()` does. While another thread is inside a
`print`, a wait leaves the buffer alone. *(ADR 1698)*

```ail rules=std.io.11
use std.time

fn main()
    print("waiting")      # a reader of the pipe sees this before the sleep
    time.sleep_ms(10)
    print("done")
```

## Processes: `std.proc`

**std.proc.1** — `run(cmd str, args List[str], input str?, timeout_ms int?) Output ! ProcError`
runs the
program `cmd` with the arguments `args`, directly and without a shell, and
waits for it. `cmd` is found on `PATH` unless it contains a path separator.
On Windows the search also tries each extension of `PATHEXT`, so `"npm"`
starts `npm.cmd` (ADR 0504), and it looks in the system directory, in the
Windows directory and then in the directories of `PATH` in order, so a tool's
own `tar` on `PATH` never replaces the system's. The current directory is not
searched: an entry of `PATH` that is not a full path is skipped. A `cmd` with a
path and no extension is tried with those extensions, and then as it is written
when that file is a program (it begins `MZ`). A batch file (`.cmd`, `.bat`) runs through the
system's command interpreter, which reads its command line as a shell does:
an argument with `&`, `|`, `<`, `>`, `^`, `(` or `)` is passed between quotes,
and one with `"`, `%` or a line break, which no quoting keeps from being read
as a command, fails as a `ProcError` of kind `other`, as does an argument
with a NUL on every system. The process inherits the working directory and the environment (`run_with` changes them, std.proc.11-13), reads an
empty standard input, and its standard output and standard error are
captured. It gets no other file or connection this program has open (a
listener or a UDP socket stays open in it, `std.net.103`, `std.net.118`), and
`SIGPIPE` at its default action. The result is `struct Output { status int, out str, err str }`:
the exit status (128 plus the signal number if a signal ended it, as shells
report it) and the captured text, with bytes that aren't UTF-8 as U+FFFD. A
process that runs and fails is a successful `run` with a nonzero
`status`; only a process that can't start is a `ProcError`. *(ADR 0160)*

```ail norun rules=std.proc.1
use std.proc

fn main() !
    r := proc.run("git", ["status", "--short"])?
    if r.status != 0
        print("git failed: {r.err}")
```

**std.proc.2** — `run` takes two optional parameters after `args`, which
may be left off from the end (ADR 0284): `input str?` and
`timeout_ms int?`. With `input`, the process reads that text as its
standard input, which is then closed; `none` gives an empty input. With
`timeout_ms`, a process still running after that many milliseconds is
killed and `run` fails with `ProcError` of kind `timed_out`; its output is
discarded. The limit, like the one of `start` (`std.proc.4`), runs on the
monotonic clock (`std.time.3`): a change of the system's time never shortens or
lengthens it. A negative `timeout_ms` traps. Standard output already printed
is written before the process starts. *(ADR 0282)*

**std.proc.3** — `which(name str) str?` returns the path of the program
that `run(name, ...)` would start, or `none` when there is none: `name`
itself when it contains a separator and is an executable file, otherwise
the first executable `DIR/name` for the directories of `PATH` in order
(on Windows, also with each extension of `PATHEXT`, and in the directories
`run` looks in, `std.proc.1`). *(ADR 0282)*

```ail rules=std.proc.2,std.proc.3
use std.proc

fn main() !
    if proc.which("sort") == none
        return
    r := proc.run("sort", [], "b\na\n", 2000)?
    print(r.out)
```

**std.proc.4** — `start(cmd str, args List[str], timeout_ms int?) Child !
ProcError` starts the program as `run` does (`std.proc.1`) and returns at once
with a `proc.Child`, `unique struct Child { pid int, stdin Channel[str], out
Channel[str], err Channel[str] }`. (`spawn` is a keyword, so the function is
`start`.) `timeout_ms` may be left off; a process still running after that
many milliseconds is killed (`std.proc.6`); a negative value traps. A process
that can't start is a `ProcError`, a cancelled task starts none (kind
`cancelled`, `conc.cancel.2`). *(ADRs 0424–0425)*

**std.proc.5** — The streams of a child are channels. `c.out` and `c.err`
hold the lines the child writes to standard output and standard error, in
order, without the line end (`\n` or `\r\n`; a last line with no end
counts), with bytes that aren't UTF-8 as U+FFFD. Each is closed when the
stream ends, so `recv` gives `none`, `for line in c.out` ends, and
`task.select` (`conc.select.1`) can wait on both. A child that writes more
than a task reads is never blocked: lines queue without a limit. `c.stdin`
takes text: `c.stdin.send(text)` writes it to the child's standard input
at once, without waiting, and `c.stdin.close()` ends the input (a child that
reads until the end of its input needs the `close`). Sending to a child that
has exited is not an error. All three are `Channel[str]`, so a task can be
passed `c.out` and read it while another task writes `c.stdin`. *(ADR 0425)*

**std.proc.6** — `wait(move c Child) int ! ProcError` waits for the child to
exit and returns its status as `run` does (`std.proc.1`). It fails with
`ProcError` of kind `timed_out` when the time limit of `start` killed the
child, and of kind `cancelled` (after killing the child) in a cancelled task.
While it waits, other tasks run, so a task can write the child's input or read
its output meanwhile. Lines the child wrote before it exited stay readable
from `out` and `err`. *(ADR 0428)*

**std.proc.7** — A `Child` is a unique value (`own.uniq.1`): it can't be
copied, and `wait` and `kill` take it with `move` (`own.move.2`), so a child
is waited or killed once. `kill(move c Child) int` ends the child at once
(with `SIGKILL`; `TerminateProcess` on Windows), waits for it and returns its
status (137 on Unix). A child that is neither waited nor killed when the
program ends is killed then, so no program leaves a process running. macOS has no
parent-death signal: there this holds when the program ends by returning from
`main`, by `io.exit` or by a trap, and a program ended by a signal (`SIGKILL`
among them) leaves its children running. Ending a child
ends the process started, not what that process started in turn; for a `.cmd` or
`.bat` file on Windows, which `cmd.exe` runs, it ends what the file started too.
`start_detached` (`std.proc.17`) is not a child. *(ADR 0425)*

**std.proc.8** — `run_bytes(cmd str, args List[str], input bytes?, timeout_ms
int?) RawOutput ! ProcError` is `run` with `bytes` in and out: `input` is
written to the process's standard input as it is, and `struct RawOutput {
status int, out bytes, err bytes }` holds what it wrote, undecoded. Everything
else, including the trailing optional arguments, the time limit, the failure
kinds and the effects, is that of `run`. `Output` is unchanged, with
`out` and `err` as `str`. *(ADR 0417)*

```ail
use std.proc

fn main() !
    c := proc.start("sort", [])?
    c.stdin.send("b\na\n")
    c.stdin.close()
    for line in c.out
        print(line)
    print(proc.wait(move c)?)
```

```ail rules=std.proc.8
use std.proc

fn main() !
    r := proc.run_bytes("sort", [], b"b\na\n")?
    print("{r.status} {r.out.len()}")
```

**std.proc.9** — `Output` (the result of `proc.run`) has the methods `text()`
and `ok()`, and no others. Each takes no arguments, and neither changes the
value: a call with an argument, or an unknown name, is an error. *(ADR 0733)*

**std.proc.10** — `o.text() str` is the standard output followed by the standard
error, with nothing between them. `o.ok() bool` is `o.status == 0`. *(ADR 0733)*

```ail rules=std.proc.9,std.proc.10
use std.proc

fn main() !
    r := proc.run("echo", ["hello"])?
    print(r.ok())                         # true
    print(r.text().len() > 0)             # true
```

**std.proc.11** —
`run_with(cmd, args, opts RunOptions) Output ! ProcError`,
`run_bytes_with(cmd, args, opts) RawOutput ! ProcError`,
`start_with(cmd, args, opts) Child ! ProcError` and `options() RunOptions`
run a command in a directory or with a child environment: `options()` gives
`struct RunOptions { cwd str?, env Map[str, str], clear_env bool, input str?,
data bytes?, timeout_ms int?, memory_limit int? }` with no directory, no
variables, `clear_env` false, no input, no time limit and no memory limit
(`std.proc.22`). Each `_with` form is its plain form with
those options and everything else unchanged. The input is `input` or `data`,
whichever is set (either works with both `run` forms); a call with both set
traps. `timeout_ms` is the time limit of `std.proc.2` and `std.proc.4`; a
negative value traps. The struct can also be written in full,
`proc.RunOptions(...)`. *(ADR 1213)*

**std.proc.12** — With `cwd`, the process starts in that directory. A `cmd`
that names a relative path (it has a separator) is found under `cwd`; a bare
name is still found on the program's own `PATH`. A `cwd` that isn't a
directory the process can enter is a `ProcError` whose `cmd` is the directory,
of kind `not_found`, `not_dir` or `permission`. *(ADR 1213)*

**std.proc.13** — The process inherits the environment, except that each
variable of `env` is set, replacing an inherited one of the same name (letter
case ignored on Windows, `std.env.5`). With `clear_env` it gets only the
variables of `env`. A name that is empty or holds `=` traps; a name or value
that holds a NUL is a `ProcError` of kind `other`. *(ADR 1213)*

```ail rules=std.proc.11,std.proc.12,std.proc.13
use std.proc

fn main() !
    mut opts := proc.options()
    opts.cwd = "/"
    opts.env = {"GREETING": "hello"}
    opts.input = "b\na\n"
    opts.timeout_ms = 5000
    r := proc.run_with("sh", ["-c", "pwd; echo $GREETING; sort"], opts)?
    print(r.out)                           # /, hello, a, b on four lines
```

**std.proc.14** — `start_with` starts a child as `start` does (`std.proc.4`)
in `cwd` with the environment of `std.proc.13` and the time limit
`timeout_ms`. Its input goes through `c.stdin` (`std.proc.5`), so options with
`input` or `data` set trap. Options whose `input` or `data` was set to a literal
earlier in the same block, with nothing between that could change it, are a
compile-time error. *(ADR 1213)*

```ail rules=std.proc.14
use std.proc

fn main() !
    mut opts := proc.options()
    opts.env = {"NAME": "child"}
    c := proc.start_with("sh", ["-c", "echo $NAME"], opts)?
    for line in c.out
        print(line)                        # child
    print(proc.wait(move c)?)              # 0
```

**std.proc.15** — `pid() int` is the process id of the running program. Needs
the `env` capability. *(ADR 1213)*

```ail rules=std.proc.15
use std.proc

fn main()
    print(proc.pid() > 0)                  # true
```

**std.proc.16** — `drop_privileges(user str, group str) ! ProcError` makes the
program run on as `user` and `group`, so a server started as root binds its
ports and then gives root up. Each is a name or a number; `group` `""` is the
user's own group. The supplementary groups become that one group, then the
group and the user change, and the change is checked: afterwards the program
can't take root back. A user or group that doesn't exist fails with kind
`not_found` (`cmd` names it), a change the program may not make (it isn't root)
with `permission`, and Windows with `other`. Dropping to the user the program
already runs as changes nothing. Linux changes the user of one thread at a
time, so on Linux the call traps (`std.proc.16`) when the program already runs
more than one thread: call it before starting tasks or servers, right after
`net.listen`. Needs the `proc` and `io` capabilities. *(ADR 1538)*

```ail rules=std.proc.16
use std.proc

fn main()
    proc.drop_privileges("no-such-user", "") else err
        print(err.kind)                    # proc.ProcKind.NotFound
```

**std.proc.17** — `start_detached(cmd str, args List[str], opts RunOptions)
int ! ProcError` starts a program that outlives this one and returns its
process id. The program is found and started as by `start_with`, in `cwd`
with the environment of `std.proc.13`, but it gets this program's own
standard input, output and error (no pipes) and every descriptor that stays
open in children, such as listeners (`std.net.103`) and UDP sockets
(`std.net.118`). Nothing waits for it or kills it: `std.proc.7` does not
apply, and it keeps running when this program exits. It runs in a session of
its own (a process group of its own on Windows), so a terminal's interrupt or
hang-up meant for this program doesn't reach it, and once it exits the system
reaps it. Options with `input`, `data` or `timeout_ms` set trap. Failures are
those of `start` (`std.proc.1`, `std.proc.12`). A program hands its sockets
to a new version of itself with it: it passes `l.fd()` and `u.fd()` as
arguments, the new process adopts them (`ListenOptions.fd`), and the old one
finishes its requests and exits. Needs the `proc` and `io` capabilities.
*(ADR 1545)*

```ail norun rules=std.proc.17
use std.env
use std.net
use std.proc

fn main() !
    l := net.listen_with("0.0.0.0:8080", net.listen_options())?
    pid := proc.start_detached(env.program(), ["--listener-fd", "{l.fd()}"], proc.options())?
    print("new server: process {pid}")
```

**std.proc.18** — `terminate(pid int) bool` asks the process `pid` to end
(`SIGTERM`), so a program that cleans up on that signal (stops its own
children, removes its temporary files) can. It returns whether the request
was delivered: `false` for no such process or one this program may not
signal. An id outside 1 to 2^31 - 1 names no process here and in
`std.proc.19`-`std.proc.21` (to the system -1 and its 32-bit twin 4294967295
are every process, and 0 the program's own group): nothing is signalled. On Windows no signal asks a process without a console to end, so it
ends at once as `kill_pid` does. The process is not waited: a `Child` is
still waited with `wait`. Needs the `proc` and `io` capabilities. *(ADR 1632)*

**std.proc.19** — `kill_pid(pid int) bool` ends the process `pid` at once
(`SIGKILL`; `TerminateProcess` on Windows) and returns whether it was
signalled. `kill(move c)` (`std.proc.7`) is the call for a `Child` this task
holds; `kill_pid` is for a process known by its id, such as a child another
task waits for. Needs the `proc` and `io` capabilities. *(ADR 1632)*

**std.proc.20** — `alive(pid int) bool` is whether a process with the id
`pid` exists (one that has exited but is not yet waited counts until it is).
Needs the `proc` and `io` capabilities. *(ADR 1632)*

**std.proc.21** — `memory(pid int) int?` is how many bytes of memory the
process `pid` holds, or `none` when there is no such process or the system
won't say: on Linux its resident memory plus its swap (`VmRSS` and `VmSwap`),
on macOS its physical footprint (the figure Activity Monitor shows), on
Windows its private bytes. A supervisor polls it to stop a tool that grows
past a limit. Needs the `proc` and `io` capabilities. *(ADR 1632)*

Under `--allow` (`eff.allow.5`) these four name no program, so only an
unscoped `proc` permits them.

```ail rules=std.proc.18,std.proc.19,std.proc.20,std.proc.21
use std.proc

fn main() !
    mut c := proc.start("sleep", ["30"])?
    print(proc.alive(c.pid))                 # true
    print(proc.memory(c.pid) != none)        # true
    print(proc.terminate(c.pid))             # true
    print(proc.wait(move c)?)                # 143: ended by SIGTERM
    print(proc.memory(-1) == none)           # true
```

**std.proc.22** — With `memory_limit` (bytes) set, the `_with` forms watch the
child's memory as `memory` (`std.proc.21`) reads it, about every 250
milliseconds while the program waits for the child or reads its output (for
`start_with`, in `recv`, `for line in c.out` and `wait`). Past the limit the
child is asked to end (`terminate`, `std.proc.18`), and ended at once five
seconds later if it still runs, so a tool that cleans up on `SIGTERM` (stops
its own children) can. The call then fails with `ProcError` of kind
`over_memory`: `run_with` and `run_bytes_with` after the child has exited,
`wait` for a `start_with` child; what the child wrote before stays readable from
`out` and `err`. On Linux and macOS only the child itself is measured, not
processes it starts. On Windows the child and every process it starts are
measured together and ended together, at once, and a time limit or `kill` ends
them all too, also one it starts detached (`std.proc.17`): Git's `bin\sh.exe` is a launcher that starts the real `sh`, and `exec`
in a Windows `sh` starts a second process, so the child alone
is not the program that grows. A limit of 0 or less traps. Needs the `proc` and
`io` capabilities. *(ADR 1640, ADR 1694)*

```ail norun rules=std.proc.22
use std.proc

fn main() !
    mut opts := proc.options()
    opts.memory_limit = 50000000           # 50 MB
    # `tail` keeps the line it reads, and /dev/zero has no line end: it grows.
    r := proc.run_with("tail", ["/dev/zero"], opts) else err
        print(err.kind)                    # proc.ProcKind.OverMemory
        return
    print(r.status)
```

**std.proc.23** — `start_pty(cmd str, args List[str], opts RunOptions, cols
int, rows int) Child ! ProcError` starts a program as `start_with` does
(`std.proc.14`), on a terminal of its own (a pseudo-terminal; a pseudo console
on Windows) of `cols` columns and `rows` rows instead of pipes. The program
finds a terminal on its standard input, output and error, so it behaves as it
does in a terminal window: a shell prompts and edits lines, and tools use
colour and draw full screens. The terminal is the controlling terminal of a new
session, and Ctrl+C typed to it reaches only the programs on it. The child gets
`TERM=xterm-256color` whatever this program's own `TERM` is, unless `opts.env`
sets `TERM` or `opts.clear_env` is true. `cols` and `rows` are from 1 to
32767; any other number traps, as do options with `input` or `data` set.
Failures are those of `start_with`, and kind `other` when the system gives no
terminal (Windows before 10 version 1809). Needs the `proc` and `io`
capabilities. *(ADR 1664)*

**std.proc.24** — The streams of a child on a terminal are channels as in
`std.proc.5`, but they carry what the terminal carries. `c.out` gives the
output in pieces as it arrives, not in lines: nothing is removed, a prompt with
no line end arrives at once, and where one piece ends and the next begins means
nothing. A character is never split between two pieces, and bytes that aren't
UTF-8 are U+FFFD. The output holds escape sequences, the echo of what is typed,
and `\r\n` for a line end. A terminal has one output, so what the program
writes to standard error is in `c.out` too and `c.err` is closed from the
start. `c.stdin.send(text)` types `text`: Enter is `"\r"`, Ctrl+C `"\u{3}"`,
and the other keys are the sequences a terminal sends. `c.stdin.close()` types
the end of input (Ctrl+D; Ctrl+Z and Enter on Windows), and nothing can be sent
after it. *(ADR 1664)*

**std.proc.25** — `wait` and `kill` take a child on a terminal as any other
(`std.proc.6`, `std.proc.7`), and `timeout_ms` and `memory_limit` apply. When
the child ends its terminal closes: what it wrote before stays readable from
`c.out`, which is then closed, and programs it left on the terminal lose it.
*(ADR 1664)*

**std.proc.26** — `resize(c Child, cols int, rows int)` changes the size of the
child's terminal, and the programs on it are told (`SIGWINCH` on Linux and
macOS). It does not consume `c`. A child that has ended is not an error. It
traps for a child that `start_pty` did not start, and for a size outside
`std.proc.23`'s range. Needs the `proc` and `io` capabilities. *(ADR 1664)*

```ail norun rules=std.proc.23,std.proc.24,std.proc.25,std.proc.26
use std.proc

fn main() !
    c := proc.start_pty("sh", ["-c", "stty size; read name; echo hello $name"], proc.options(), 80, 24)?
    c.stdin.send("ann\r")
    proc.resize(c, 120, 40)
    mut screen := ""
    for piece in c.out
        screen = "{screen}{piece}"
    print(screen.contains("hello ann"))    # true
    print(proc.wait(move c)?)              # 0
```

## Signals: `std.os`

**std.os.1** — `signals(names List[str]) Channel[str]` returns a channel that
receives the name of each listed signal as the operating system delivers it to
the program. The names are `"HUP"`, `"INT"`, `"QUIT"`, `"TERM"` and `"WINCH"`;
the value is the same name. Receiving uses the ordinary channel methods
(`recv`, `try_recv`, `recv_for`, `task.select`) and, like a child's output
(std.proc.5), needs no task: a receiver that finds the channel empty waits for
a signal. Signals of one kind that arrive before a receiver looks are delivered as one
value. Every
channel that names a signal gets its own copy. While a channel is open, the
named signals no longer end the program. Needs the `proc` capability.
*(ADR 1011)*

**std.os.2** — `signals` traps when the list is empty or names a signal other
than those of std.os.1. *(ADR 1011)*

**std.os.3** — `ch.close()` on a signal channel ends it: queued names can
still be received, then `recv` gives `none`. When the last open channel naming
a signal is closed, that signal's default action returns. `ch.send(v)` on a
signal channel has no effect. `signals` traps if the system refuses the
handler. *(ADR 1011)*

**std.os.4** — On Windows, `"INT"` is Ctrl-C and Ctrl-Break, and `"TERM"` is
the console closing, the user logging off and the system shutting down (Windows
ends the program a few seconds later whatever the program does). `"HUP"`,
`"QUIT"` and `"WINCH"` are accepted and never delivered there. *(ADR 1011)*

```ail norun rules=std.os.1,std.os.2,std.os.3,std.os.4
use std.os

fn main()
    stop := os.signals(["INT", "TERM"])
    name := stop.recv() else return
    print("{name}: shutting down")
    stop.close()
```

**std.os.6** — `service(name str) ! IoError` makes the program the Windows
service `name`: it registers with the Service Control Manager and reports the
service running. It fails with kind `other` when the Service Control Manager
did not start the process (so one program also runs from a console), when
`name` is empty or longer than 256 bytes, on a second call, and on ARM64
Windows for now. On Linux and macOS it does nothing and succeeds, since
systemd and launchd need no call. Needs the `proc` capability. *(ADR 1517)*

**std.os.7** — While the program runs as a service, a stop or shutdown request
from the Service Control Manager is delivered as `"TERM"` to the channels of
`signals` (std.os.1) and the service is reported stopping; when no open channel
names `"TERM"`, the service is reported stopped and the process ends, as an
unhandled `"TERM"` ends it elsewhere. When the program ends, however it ends,
the service is reported stopped with the exit status, so a trap shows as a
failed service. *(ADR 1517)*

```ail norun rules=std.os.6,std.os.7
use std.os

fn main()
    os.service("example") else err
        print("not started as a service: {err.kind}")
    stop := os.signals(["INT", "TERM"])
    sig := stop.recv() else return
    print("stopping on {sig}")
    stop.close()
```

**std.os.5** — `hostname() str` is the machine's host name as the system
reports it (`gethostname`; the DNS host name on Windows), or `""` when it
gives none. Needs the `env` capability. *(ADR 1213)*

```ail rules=std.os.5
use std.os

fn main()
    print(os.hostname().len() > 0)         # true
```

**std.os.8** — `memory() int` is the machine's physical memory in bytes as the
system reports it (`sysinfo` on Linux, `hw.memsize` on macOS,
`GlobalMemoryStatusEx` on Windows), or 0 when it gives none. It is the
machine's, not a limit set on the process (`memory_limit`, std.os.11).
Needs the `env` capability. *(ADR 1576)*

```ail rules=std.os.8
use std.os

fn main()
    print(os.memory() > 0)                 # true
```

**std.os.9** — `swap_used() int` is the swap in use in bytes as the system reports
it (`sysinfo` `totalswap - freeswap` on Linux, `vm.swapusage` on macOS, page file in use
less physical memory in use from `GlobalMemoryStatusEx` on Windows), or 0 when there is
none or it gives none. Needs the `env` capability. *(ADR 1649)*

```ail rules=std.os.9
use std.os

fn main()
    print(os.swap_used() >= 0)             # true
```

**std.os.10** — `memory_available() int` is the memory in bytes that programs can
still take without anything being swapped, as the system reports it: free memory and
the file pages it can let go (`MemAvailable` on Linux; free, file-backed and purgeable
pages on macOS; `ullAvailPhys` on Windows), or 0 when it gives none. It changes from
call to call, and as `memory` it is the machine's, not what a limit on the process
leaves. Needs the `env` capability. *(ADR 1763)*

```ail rules=std.os.10
use std.os

fn main()
    print(os.memory_available() <= os.memory())  # true
```

**std.os.11** — `memory_limit() int` is the memory in bytes the system holds this
program to where that is less than the machine's: on Linux the limit of its
control group (a container's or a systemd slice's), the lowest of its own and
those above it; on Windows that of its job. It is 0 when nothing holds it, and
always on macOS. A program that sizes a cache takes the smaller of `memory()`
and this. Needs the `env` capability. *(ADR 1908)*

```ail rules=std.os.11
use std.os

fn main()
    limit := os.memory_limit()
    room := if limit > 0 then limit.min(os.memory()) else os.memory()
    print(room > 0)                        # true
```

## Counting: `Map[K, int]`

**std.count.1** — `m[k] += 1` adds one to the count at `k`, and starts the count
at zero when `k` is absent. The receiver must be `mut`, and the map's values must
be `int`. *(ADR 0732)*

**std.count.2** — `m.top(n int) List[K]` is the `n` keys with the largest counts,
largest first. Keys with equal counts keep their insertion order. A count of zero
or less gives `[]`. `m` is not changed. *(ADR 0732)*

```ail rules=std.count.1,std.count.2
fn main()
    mut counts := Map[str, int]()
    for word in ["b", "a", "b", "c", "b", "a"]
        counts[word] += 1
    print(counts.top(2))                  # ["b", "a"]
    print(counts.top(0))                  # []
```

## Memory for C: `std.mem`

**std.mem.1** — `std.mem` has `cstr(s str) *u8`, which returns a new
NUL-terminated copy of `s`; `from_cstr(p *u8) str`, which reads a
NUL-terminated string (invalid UTF-8 becomes U+FFFD); `alloc(n, example) *T`,
`cast(p, example) *T`, `null() *u8` and `free(p)` (`unsafe.mem.3`). Each is an unsafe operation (`unsafe.op.1`), and a block that is
not freed leaks. The rules for bad pointers are `unsafe.mem.1-2`. *(ADR 0434)*

```ail fragment rules=std.mem.1
use std.mem

extern c fn strlen(s *u8) int

fn c_length(text str) int
    unsafe
        p := mem.cstr(text)
        n := strlen(p)
        mem.free(p)
        n
```

**std.mem.2** — `mem.copy(dst *u8, src List[u8])` copies the bytes of `src`
to `dst`, read where the list keeps them: one copy and no new value. It
copies exactly `src.len()` bytes. That `dst` has room for them is the
caller's promise; the call is an unsafe operation (`unsafe.op.1`). An empty
`src` copies nothing and looks at no pointer, so `dst` may then be null or
the end of a block. Otherwise a null `dst` traps (`unsafe.ptr.4`), and so
does a copy that would run past the end of a block that `std.mem` allocated
or into one that was freed (`unsafe.ptr.5-6`); nothing is copied then. The
list is not changed and need not outlive the call. *(ADR 1769)*

```ail rules=std.mem.2
use std.mem

fn main()
    mut record := List[u8]()
    record.push_u32_le(7)
    record.push_f32_le(1.5)
    unsafe
        block := mem.alloc(8, 0.to_u8())
        mem.copy(block, record)
        print(block.read())               # 7
        mem.free(block)
```

## Network: `std.net`

**std.net.1** — Every function of `std.net` has the effects `net` and
`io` (`eff.infer.4`), so `--deny net`, a package's capability grants and
`--deterministic` (`eff.det.1`) cover it; `serve` and `listen` add `net.serve`
(`std.net.14`). *(ADR 0283, ADR 0422)*

**std.net.2** — `get(url str) Response ! NetError` sends an HTTP/1.1 `GET`
to an `http://` or `https://` URL (`std.net.5`)
and returns `struct Response { status int, headers Map[str, str], body str }`:
the status code, the headers with names in lowercase in the order they
arrived (a repeated header's values joined with `, `), and the body as
text, with bytes that aren't UTF-8 as U+FFFD. A response with any status is
a success; only a request that gets no response fails. A host name is
found without regard to the case of its letters. Redirects (`301`,
`302`, `303`, `307`, `308` with a `Location`) are followed, at most five.
Connecting, and each read and write, time out after 30 seconds.
*(ADR 0283)*

**std.net.3** — `post(url str, body str, content_type str) Response ! NetError`
sends `body` as an HTTP/1.1 `POST` with that `Content-Type`, and returns
the response as `get` does, without following redirects. *(ADR 0283)*

**std.net.4** — A failure is `error struct NetError { url str,
kind net.NetKind, message str }`: the URL given, a kind, and a sentence for
people. `net.NetKind` is `BadUrl` (not `http://` or
`https://HOST[:PORT][/PATH]`, or not an address `HOST:PORT`), `BadRequest`
(a method, header name or header value the request or response may not
carry, `std.net.6`), `Tls` (the TLS handshake or connection failed,
`std.net.5`), `NotFound` (the host has no address), `Refused`, `TimedOut`,
`Closed` (the connection or server was closed, or the waiting task was
cancelled, `std.net.9`), `Bind` (the address is in use or not permitted,
`std.net.9`), `Protocol` (a malformed response, a response line over 64 KiB, or
too many redirects) or
`Other`. When the system refused and none of these fits, the message ends with its own number for the error,
`(system error N)`, on Windows the Winsock code. *(ADR 0283, ADR 0369, ADR 0418, ADR 0419, ADR 1068)*

**std.net.5** — An `https` URL (default port 443) is fetched over TLS 1.3.
The server's certificate chain **MUST** lead to a trusted root, be within
its validity dates and allow server authentication, and its names
(subjectAltName) **MUST** include the URL's host; otherwise the request
fails with kind `tls` and a message naming the cause (for example, an
expired certificate, the names it does cover, or an untrusted issuer). The
trusted roots are the platform's, or the PEM file named by the environment
variable `SSL_CERT_FILE` when it is set. The client offers the key exchange groups X25519 and secp256r1
(P-256), sends an X25519 share, and answers a HelloRetryRequest that asks
for secp256r1 with a P-256 share, so a server that accepts only NIST curves
(PostgreSQL and MySQL by default) connects; a request for any other group
fails with kind `tls`, naming it. A server that doesn't speak TLS
1.3 fails with kind `tls`. Redirects may move between `http` and `https`.
*(ADR 0360, ADR 0366–0369)*

```ail norun rules=std.net.2,std.net.5
use std.net

fn main() !
    r := net.get("https://example.com/health") else err
        print("{err.kind}: {err.message}")
        return
    print("{r.status} {r.headers["content-type"]}")
```

**std.net.6** — `request(method str, url str, opts Options) Response ! NetError`
sends any method with options, where `struct Options { headers Map[str, str],
query Map[str, str], body str, timeout_ms int, max_redirects int, data bytes,
connect_ms int, total_ms int }`.
`options()` returns the defaults: no headers, no query, an empty body, a
30000 ms timeout and 5 redirects; write `mut o := net.options()` and set
fields. The method is made uppercase and must be an HTTP token. `headers`
are sent after the defaults `Host`, `User-Agent: ail` and `Accept: */*`, and
replace a default of the same name (case-insensitively); `Content-Length`
is the client's own and is ignored, and `Connection: close` and
`Transfer-Encoding: chunked` are honoured (`std.net.19`). A header name must be an HTTP token and a value must not contain
CR, LF or NUL: otherwise the request fails with kind `bad_request` before
anything is sent. `query` is appended to the URL, percent-encoded, after any
query the URL has. `body` is sent with a `Content-Length` (always for `POST`,
`PUT` and `PATCH`). `timeout_ms` bounds connecting and each read and write,
and must be at least 1; `connect_ms` and `total_ms` (default 0, no separate
limit) bound connecting alone and the whole request (`std.net.19`); `max_redirects` must be at least 0 (otherwise the
program traps). `get(url)` and `post(url, body, content_type)` are
`request` with the defaults. *(ADR 0418)*

**std.net.7** — Redirects (`std.net.2`) are followed only for `GET` and
`HEAD`, at most `max_redirects` times; with `max_redirects` 0 the redirect
response itself is returned, and one more redirect than allowed fails with
kind `protocol`. A relative `Location` is resolved against the URL that
gave it, by RFC 3986 section 5.2. When a redirect leaves the scheme, host or port it started
at, the headers `Authorization` and `Cookie` are dropped from the requests
that follow. Response bodies are read whole and returned as `str`: streaming
bodies are deferred until `bytes` (lane 123) and incremental reads can be
designed together, and a request that needs one uses a `Conn` (`std.net.12`)
and writes the HTTP itself. *(ADR 0418)*

**std.net.8** — A network call waits cooperatively. In a program with
tasks, a call that must wait for the network (connecting, reading, writing,
`accept`) lets the other ready tasks run, so a client and a server in one
program, or tasks that serve and ask, make progress. Without tasks it waits
and times out the same way. A wait ends with kind `closed` when its task is
cancelled (`conc.cancel.1`) or the program is shutting down. The set of
tasks that run, and the order, is the scheduler's (`conc.task.*`, ADR 0186),
not the network's. *(ADR 0420)*

**std.net.9** — `serve(addr str) Server ! NetError` listens for HTTP on
`HOST:PORT` (port 0 picks a free one) and returns a `Server`; failing to bind
is kind `bind`. `srv.addr() str` is the address it listens on, with the real
port. `srv.accept() Exchange ! NetError` waits for the next complete
request, from whichever connection finishes sending first, so a slow client
doesn't hold up others (running out of file descriptors or buffers, or a
client gone before it was taken, does not fail it: it waits for connections
to end), and any number of tasks may call it on one server (a
pool of workers). `srv.close()` stops listening: every waiting `accept`
fails with kind `closed`, connections still sending a request are dropped,
and an `Exchange` accepted earlier can still be answered (a graceful stop).
`struct Exchange { request Request, handle int }` and `struct Request {
method str, path str, query Map[str, str], headers Map[str, str], body str,
peer str }`. The handler form is `std.net.http` (`std.net.18`); otherwise a server is a
loop over `accept`, usually in tasks. *(ADR 0419)*

**std.net.10** — The server accepts only well-formed HTTP/1.0 and HTTP/1.1
requests and answers the rest itself, with a plain-text body, without
showing them to the program: `400` for a malformed request line or header
(including whitespace before a colon, a folded line, a missing `Host` in
HTTP/1.1, a second `Host`, a non-numeric or repeated `Content-Length`, both `Content-Length`
and `Transfer-Encoding`, `Transfer-Encoding` in HTTP/1.0, or a bad chunk: a chunk-size line over
4 KiB, space before the size, or a bare CR, LF or other control character but tab in a
chunk-size line or a trailer), `413` for a body over 16 MiB or over 16 MiB of chunk framing,
`431` for a head or a chunked body's trailers over 64 KiB, `408` when a connection takes more than 10
seconds to send a whole request, `501` for a transfer coding other than
`chunked`, and `505` for another HTTP version. `Expect: 100-continue` is
answered with `100 Continue`. `Request.path` is the target before `?`, as
sent; a target `http://HOST/PATH` (RFC 9112 section 3.2.2) gives `/PATH`, and `HOST` as the `host` header; `query` is the rest, split at `&` and `=`, with `%XX` and `+`
decoded (a repeated key keeps its last value); header names are lowercase
and a repeated header's values are joined with `, ` (`Cookie` with `; `); `body` is the decoded
body as text, bytes that aren't UTF-8 as U+FFFD; `peer` is the client's
address. *(ADR 0419)*

**std.net.11** — `ex.respond(r Response) ! NetError` sends the response and
answers it. The server keeps the connection open for the next request when
the client allows it (`std.net.22`), and otherwise sends `Connection: close`
and closes it. The status must be 100 to 599; header names must be
tokens and values must not contain CR, LF or NUL; otherwise `respond` fails
with kind `bad_request` and the exchange stays open to be answered again.
`Content-Length`, `Connection` and `Transfer-Encoding` in `r.headers` are
ignored (the server frames the response). A body is sent with a
`Content-Type` of `text/plain; charset=utf-8` unless `r.headers` has one;
`1xx`, `204` and `304` responses have no body; a reply to `HEAD` has the
headers a `GET` would have and no body. Answering twice, or after the
server's peer is gone, fails with kind `other` or `closed`. An exchange that
is never answered keeps its connection until the program ends. *(ADR 0419)*

**std.net.12** — `listen(addr str) Listener ! NetError` and `connect(host
str, port int) Conn ! NetError` are raw TCP. `l.accept() Conn ! NetError`
(any number of tasks may wait; `l.close()` on another task ends a waiting
`accept` with kind `Closed` within 200 ms), `l.addr() str` and `l.close()` match
`Server`. A `Conn` has `c.read(max int) str ! NetError`: waits for at
least one byte and returns up to `max` bytes as text, never splitting a
character across two reads (so it may return up to three bytes more), and
`""` at the end of the stream; `c.read_line() str? ! NetError`: a line
without its `\n` or `\r\n`, or absent at the end of the stream;
`c.write(text str) ! NetError`; `c.set_timeout(ms int)` (default 30000):
how long a read, write or connect may make no progress before kind
`timed_out`; `c.group_writes(on bool)` (default false): whether a write of a
few KiB first lets the other ready tasks of its worker run, so that a server
with many connections sends their replies close together and wakes its peers
less often. The write still sends, and reports its failure, before it
returns, but it waits for the task that is running: turn it on only when no
task of the program computes for long, or blocks its thread, between two
waits; `c.peer() str`; and `c.close()`. A `Conn` and a `Server`
handle are used from one task at a time (`Server.accept` excepted; a `Conn`
may be read in one task while another writes, `std.net.http2.19`; a read by a second task waits for the first to return). After
`close`, every operation fails with kind `closed`. `read_bytes` and
`write_bytes` are the undecoded forms (`std.net.16`). *(ADR 0421; `group_writes`: ADR 1516, amendment 2026-12-26)*

**std.net.103** — `listen_with(addr str, opts ListenOptions) Listener ! NetError` is `listen` with options. `listen_options() ListenOptions` gives the defaults: `reuse_port` false, `backlog` 511, `fd` -1; `backlog` (1 to 65535, else kind `bad_request`) is how many connections the kernel queues before `accept` takes them, capped by the system's own limit; `listen` asks for 4096 ([ADR 1516](../decisions/1516-tasks-park-on-their-worker.md)); `reuse_port` true sets `SO_REUSEPORT`, so listeners of any process of the same user can bind the same address and port, each also asking for it; on Linux the kernel spreads new connections over them. It fails with kind `other` on Windows. `fd` 0 or more adopts an inherited listening socket instead of opening one, and `addr` then only names it in messages (`""` allowed); a descriptor that isn't a listening TCP socket fails with kind `bad_request`, and Windows fails with kind `other`. `l.fd() int` is the listener's descriptor (a socket handle on Windows), or -1 once it is closed. On Linux and macOS a listener's descriptor stays open in child processes (`std.proc`; a connection's does not, `std.proc.1`), so a program hands its listeners to a new version of itself by passing `l.fd()` to it, for upgrades with no refused connection. *(ADR 1537)*

```ail norun rules=std.net.103
use std.net

fn main() !
    mut o := net.listen_options()
    o.reuse_port = true
    o.backlog = 4096
    l := net.listen_with("0.0.0.0:8080", o)?
    print("listening on descriptor {l.fd()}")
    l.close()
```

**std.net.117** — `udp_with(addr str, opts ListenOptions) Udp ! NetError` is `udp` (`std.net.73`) with the options of `std.net.103`: `reuse_port` true sets `SO_REUSEPORT` before binding, so UDP sockets of any process of the same user can bind the same address and port, each also asking for it (kind `other` on Windows); `fd` 0 or more adopts an inherited UDP socket instead of opening one, and `addr` then only names it in messages (`""` allowed); a descriptor that isn't an IPv4 UDP socket fails with kind `bad_request`, and Windows fails with kind `other`. `backlog` is checked as for `listen_with` and otherwise unused. Effects and policy are those of `udp`. *(ADR 1545)*

**std.net.118** — `u.fd() int` is the UDP socket's descriptor (a socket handle on Windows), or -1 once it is closed. On Linux and macOS it stays open in child processes, including a detached one (`std.proc.17`), so a server's UDP port (QUIC, DNS) moves to a new version of the server with `udp_with` as its listeners do. *(ADR 1545)*

```ail norun rules=std.net.117,std.net.118
use std.net

fn main() !
    mut o := net.listen_options()
    o.reuse_port = true
    u := net.udp_with("0.0.0.0:4433", o)?
    print("UDP on descriptor {u.fd()}")
    u.close()
```

**std.net.13** — `connect_tls(host str, port int) Conn ! NetError` connects
and runs the TLS 1.3 handshake of `std.net.5` for `host`, with the same
certificate rules, and returns a `Conn` that reads and writes the
decrypted stream. Failures are kind `tls`, or the transport's kind during
the handshake. Closing a TLS connection, on either side, first sends the
`close_notify` alert (RFC 8446, 6.1), so the peer can tell the end of the
stream from a cut connection. `connect_tls` follows `HTTPS_PROXY` and `NO_PROXY` as an `https://` request does (`std.net.30`): it dials the proxy, opens a `CONNECT` tunnel to `host:port`, and runs TLS inside it; `c.peer()` then names the proxy. The server side is `serve_tls` and `listen_tls`
(`std.net.46`). *(ADR 0421, ADR 0360, ADR 1237, ADR 1367, ADR 1404)*

**std.net.14** — Serving needs a capability of its own. `serve`,
`listen` and `listen_with` have the effects `net`, `net.serve` and `io`; every other `std.net`
function and the methods of `Server`, `Exchange`, `Listener`, `Conn` and `Udp`
have `net` and `io`. `--deny net.serve` refuses a program that can start a
server and still lets it be a client; `--deny net` and `--deterministic`
refuse both, and a package's `caps` list names `net.serve` separately
(`eff.cap.4–5`). *(ADR 0422, ADR 1239)*

**std.net.15** — Targets: Linux x86-64 and macOS ARM64 run the same code
over the platform's sockets. On Windows the sockets are Winsock, called
by the native runtime (`win_net`); the code uses nothing else (ADR 0004). *(ADR 0423)*

**std.net.16** — Bodies as `bytes`. *(ADR 0416)*
- `get_bytes(url str)`, `post_bytes(url str, data bytes, content_type str)`
  and `request_bytes(method str, url str, opts Options)` act as `get`, `post`
  and `request` but return `struct RawResponse { status int, headers
  Map[str, str], data bytes } ! NetError`: the body undecoded. `Response.body`
  stays a `str`, the same bytes with each invalid UTF-8 sequence as U+FFFD.
- `Options` has a last field `data bytes`, empty from `options()`. A request
  sends `data` as its body when it isn't empty, and `body` otherwise.
- `Request` has a field `data bytes`: the body the server received, as
  it arrived (`body` is its lossy text), and a last field `server int`, the
  handle `req.stop()` uses (`http.serve.1`).
- `ex.respond_bytes(status int, headers Map[str, str], data bytes) !
  NetError` answers an `Exchange` with `data` as the body; it checks the
  status and headers as `respond` does.
- `Conn.read_bytes(max int) bytes ! NetError` waits for at least one byte and
  returns up to `max`, empty at the end of the stream; it fails as `read`
  does, and `Conn.write_bytes(data bytes) ! NetError` writes all of `data`.

**std.net.17** — Repeated headers. `Response` and `RawResponse` have a last
field `all_headers Map[str, List[str]]`: each header name in lowercase with
every value it arrived with, one by one and in order (a `Set-Cookie` whose
`Expires` holds a comma stays whole); `headers` still joins them with `, `
(`std.net.2`). `net.Response(...)` may leave `all_headers` out: it is then
empty. When a server answers with `ex.respond(r)`, each name in
`r.all_headers` is sent once per value in place of its entry in `r.headers`,
which is how to send several `Set-Cookie` headers. *(ADR 0418)*

**std.net.18** — The handler form. `use std.net.http` gives
`http.serve(addr str, handler fn(net.Request) net.Response) ! net.NetError`,
which listens on `addr` and answers every request with `handler`, and
`http.run(srv net.Server, handler) !`, which does the same on a server the
program holds and returns when `srv.close()` has stopped it. Four tasks
answer requests at once, each one at a time; a handler is a declared
function (`conc.task.*`, function values), and a client that goes away
before its answer is not a failure. *(ADR 0419)*

**std.net.19** — Persistent connections and limits. The client keeps a
connection that a response left open (HTTP/1.1, a body framed by length or
chunks, no `Connection: close`, nothing buffered beyond the response) in a
pool, up to 4 idle per scheme, host and port and 32 in all, for at most 30
seconds (less if the server's `Keep-Alive: timeout=` says so). The next
request to the same origin, redirects included, uses it; a pooled connection
the server has closed is dropped when found, and a request that fails on one
before any response byte arrived (a reset or end of file) is sent again, once, on a new
connection, whatever its method, as browsers do (ADR 0915); a request that an HTTP/2 server
says it did not process (GOAWAY below the stream's id, REFUSED_STREAM) is also sent again once,
whatever the connection (ADR 1342); a failure after a response
byte, or on a new connection, is not. The header
`Connection: close` in `opts.headers` sends that header and keeps nothing.
The header `Transfer-Encoding: chunked` sends the body of `POST`, `PUT` and
`PATCH` as chunks of at most 8 KiB, with no `Content-Length`. Interim `1xx`
responses (except `101`) are skipped. `connect_ms` (0: use `timeout_ms`)
bounds the connection attempt and `total_ms` (0: no limit) bounds the whole
request across redirects: past it a read or write fails with kind
`timed_out`, and `timeout_ms` still bounds each wait. `connect_ms` or
`total_ms` below 0 traps. The pool is safe across tasks: a connection is taken
by one request at a time, so requests from several tasks reuse idle
connections and never share a live one. *(ADR 0637)*

**std.net.20** — `use std.net.jar` gives a cookie jar, `jar.new() Jar`
(RFC 6265 basics). `j.set_cookie(url, line) bool` stores one `Set-Cookie`
line received from `url`: the `Domain` must be the host or a parent of it
and not a public suffix (`std.net.94`) other than the host itself, which
makes the cookie host-only (else the line is dropped and the result is
`false`), no `Domain` makes the cookie host-only, `Path` defaults to the
request path's directory, `Max-Age` wins over `Expires`, a cookie whose time
has passed (or `Max-Age` 0 or less) removes any cookie of the same name,
domain and path, and a cookie of the same name, domain and path replaces the
earlier one. `j.store(url, r)` stores every `set-cookie` value of a
`Response`. `j.header(url) str` is the `Cookie` header for a request to
`url`: cookies whose domain and path match, `Secure` ones only for `https`,
unexpired, the longest path first and then the oldest; `j.matching(url)`
gives them as `Cookie` values and `j.value(url, name) str?` one value.
`j.for_script(url)` gives the ones a script may read (not `HttpOnly`) by
name, and `j.set_from_script(url, line)` is `set_cookie` refusing `HttpOnly`
and any line that would replace or remove an `HttpOnly` cookie.
A line is also dropped when it holds a control character other than a tab; when
its name and value pass 4096 bytes (an attribute value past 1024 is ignored);
when a URL that is not `https` sets `Secure`, or names a `Secure` cookie of a
matching domain and path; and when a `__Secure-` name lacks `Secure` or a
`__Host-` name lacks `Secure`, `Path=/` or sets `Domain`. A jar keeps 180
cookies for one domain and 3000 in all, dropping the oldest. Only ASCII letters
of a host are case-folded.
`j.len()`, `j.clear()` and `j.drop_expired()`. *(ADR 0638)*

**std.net.21** — `j.request(method, url, opts) Response ! NetError` is
`net.request` with the jar's cookies in the `Cookie` header (added to one the
program set) and every response's cookies stored, following the redirects of
`GET` and `HEAD` itself, up to `opts.max_redirects`, so each hop carries and
stores its own cookies; a redirect leaving the origin takes neither the
program's own `Cookie` header nor its `Authorization` header along. `j.get(url)` is
`j.request("GET", url, net.options())`. *(ADR 0638)*

**std.net.22** — Server keep-alive. After answering a request that is
HTTP/1.1 without `Connection: close`, with nothing sent beyond it, and a
final (not `1xx`) response whose headers don't ask to close, the server
sends `Connection: keep-alive` and waits for the next request on the same
connection, up to 15 seconds; a connection that stays quiet is closed
without a word. Each request on it is an `Exchange` as before, the 10 second
limit of `std.net.10` applies per request, and `srv.close()` drops idle
connections. Any other request is answered with `Connection: close`.
*(ADR 0639)*

**std.net.23** — SameSite. A cookie has `same_site`: `lax` (the default, and
any unknown value), `strict` or `none`; `none` without `Secure` drops the
line (`set_cookie` gives `false`). `j.header_from(url, from, navigation)` and
`j.matching_from(...)` give the cookies for a request to `url` made from the
page `from` (`""` for one the user typed) with `navigation` true for a
top-level `GET`: within one site every cookie goes; across sites `none` ones
go, `lax` ones only on a navigation, `strict` ones never. A site is a host's
registrable domain by the Public Suffix List (`psl.site_of`, `std.net.94`). `header` and
`matching` are the same-site case. *(ADR 0640, ADR 1404)*

**std.net.24** — `srv.shutdown()` stops a `Server` listening and closes its
idle connections. A request that has already started to arrive is still
accepted and answered, with `Connection: close`; when none is left `accept`
fails with kind `closed`, as after `close`. *(ADR 0640)*

**std.net.25** — Streaming bodies. `net.open(method, url, opts) Body !
NetError` sends the request like `net.request` (redirects of `GET` and `HEAD`
included, their bodies read out) and returns after the response head, as
`struct Body { status int, headers Map[str, str], all_headers Map[str,
List[str]], handle int }`. `b.read_bytes(max) bytes ! NetError` gives the
next 1 to `max` bytes of the body, and no bytes once it has all been read;
whatever the framing (length, chunks, or up to the end of the connection).
`b.close()` ends it early and closes the connection; a body read to its end
returns its connection to the pool (`std.net.19`). Reading after `close`
fails with kind `closed`. `timeout_ms` bounds each wait for the next piece
and `total_ms` the whole request including the reading. Over HTTP/2
(`std.net.90`) the body is the stream's DATA frames. *(ADR 0716, ADR 1377)*

**std.net.26** — Content encodings. `get`, `post` and `request` (and the
`_bytes` forms) send `Accept-Encoding: gzip, deflate, br, zstd` unless the program sets
an `Accept-Encoding` header, and undo a `Content-Encoding` of `gzip`,
`x-gzip`, `deflate` (zlib or raw), `br` (`std.compress.12`) or `zstd` (`std.compress.14`) on the final response, up to 256 MiB (ADR 1372),
dropping `Content-Encoding` and `Content-Length` from its headers. A body
that does not decode fails with kind `protocol`. A program that sets
`Accept-Encoding` gets the body as sent, with its headers, and decodes it
itself with `std.compress`. `net.open` sends no `Accept-Encoding` of its own
and decodes nothing. *(ADR 0717)*

**std.net.27** — connection, DNS and timeout failures: A host that doesn't resolve, or an address with no address, fails with kind `not_found`; a refused or reset connection fails with `refused` or `closed`; a request past `connect_ms` or `total_ms` fails with `timed_out`. A `timeout_ms` or `max_redirects` out of range traps. *(ADR 0637)*

**std.net.28** — HTTP shape failures: more than `max_redirects` redirects fails with kind `protocol`, and a body that does not decode under its `Content-Encoding` fails with kind `protocol` (std.net.26). *(ADR 0717)*

**std.net.29** — Request input failures: a URL that is not `http://` or `https://HOST[:PORT][/PATH]`, or that has a control character (or a space in its host; a space after it is sent as `%20`), fails with kind `bad_url`; a content type with a line break, a method that is not an HTTP token, or a header name or value that `std.net.6` forbids, fails with kind `bad_request`. Both fail before any connection is opened. *(ADR 0784)*

```ail rules=std.net.29
use std.net

fn main()
    a := net.get("ftp://example.com") else err
        print(err.kind)   # bad_url
        net.Response(status: 0, body: "", headers: {})
    mut o := net.options()
    o.headers["a b"] = "x"
    b := net.request("GET", "http://localhost:1/", o) else err
        print(err.kind)   # bad_request
        net.Response(status: 0, body: "", headers: {})
    print(a.status + b.status)
```

**std.net.30** — Proxies: when `HTTP_PROXY` (for `http://`) or `HTTPS_PROXY` (for `https://`) is set (the lowercase name wins) and the host doesn't match `NO_PROXY` (comma-separated hosts and domain suffixes, an optional `:port`, `*` for all), the request goes through that `http://[user:pass@]host[:port]` proxy: `http` as an absolute-form request with a `Proxy-Authorization: Basic` header when the proxy URL has a user, `https` through a `CONNECT` tunnel with TLS to the origin. Loopback hosts never use a proxy. A proxy that can't be reached fails with the `std.net.27` kinds; one that answers `CONNECT` with anything but 2xx fails with kind `protocol`; a variable that isn't an `http://` proxy URL fails with kind `bad_url`. `net.connect_tls` and `net.connect_tls_within` use `HTTPS_PROXY` the same way (`std.net.13`). The native client only. *(ADR 0869, ADR 1404)*

```ail norun rules=std.net.30
use std.net

fn main()
    # With HTTP_PROXY=http://127.0.0.1:3128 in the environment, this asks the
    # proxy for http://example.test/a; with NO_PROXY=example.test it doesn't.
    r := net.get("http://example.test/a") else err
        print(err.kind)
        return
    print(r.status)
```

**std.net.31** — HTTP/2: on `https://` a new connection offers ALPN `h2` and `http/1.1` (unless `AIL_HTTP2=0` is set; `net.open` too, `std.net.90`). When the server picks `h2` the request is sent as HTTP/2 with HPACK, the pseudo-headers `:method`, `:authority`, `:scheme`, `:path` first and the other headers in a stable browser-like order, honouring flow control; the result is the same `Response` as over HTTP/1.1. A server that picks `http/1.1` or names no protocol gets HTTP/1.1. A protocol the client did not offer fails with kind `tls`; any other HTTP/2 failure (a malformed frame or header block, a block that decodes to more than the 262144 bytes of `SETTINGS_MAX_HEADER_LIST_SIZE` it announces, a header name or value with CR, LF or NUL, GOAWAY before the request is processed, RST_STREAM) fails with kind `protocol`. An idle HTTP/2 connection is kept for the next request to its origin as in std.net.19. Requests to one origin that overlap, from several tasks, are streams of one connection (up to the server's `MAX_CONCURRENT_STREAMS`, 100 until its SETTINGS arrive; tasks that start together at an origin with no connection wait for the first to dial); each response goes to its own request, and a request's timeout (`timeout_ms`, `total_ms`) cancels only its stream (`RST_STREAM`). A server's GOAWAY ends new streams on the connection; a request it did not process, or that was refused (`REFUSED_STREAM`), is sent again once on a new connection. The native client only. *(ADR 0913, ADR 1338, ADR 1377)*

```ail norun rules=std.net.31
use std.net

fn main()
    # Over HTTP/2 when the server picks `h2`; the program can't tell.
    r := net.get("https://example.test/") else err
        print(err.kind)
        return
    print(r.status)
```

**std.net.90** — `net.open` over HTTP/2: on `https://` it offers ALPN `h2` as `net.request` does (`std.net.31`; `AIL_HTTP2=0` turns it off). When the server picks `h2` the request is one stream of the origin's HTTP/2 connection, the same one the other calls of the origin use (idle, pooled, or shared by tasks that overlap), and `open` returns when the response's HEADERS arrive. `b.read_bytes(max)` gives the next 1 to `max` bytes of the stream's DATA, in the order they arrived, and no bytes once the stream has ended; no read waits for more than the next frame. A server that picks `http/1.1` gets the HTTP/1.1 streamed body of `std.net.25`. Redirects of `GET` and `HEAD` are followed as in `std.net.25`: the redirecting stream is cancelled, not read out. The `Body` is the same type over both protocols. The native client only. *(ADR 1377)*

**std.net.91** — Flow control of a streamed HTTP/2 body: the client grants the server its stream window of 6 MiB and credits it again as the program reads, so a body nobody reads stalls the server once the window is used and holds at most 6 MiB in memory. The connection window is credited when the frames arrive, so one unread body never holds up the other streams of the connection. `b.close()` before the end sends `RST_STREAM(CANCEL)` for that stream alone: the connection stays in the pool and serves the next request, and frames the server had already sent for the stream are dropped. A body read to its end leaves the connection as it was. A body that is neither read to its end nor closed keeps its stream, and so one of the connection's `MAX_CONCURRENT_STREAMS`, open. *(ADR 1377)*

**std.net.92** — Failures of a streamed HTTP/2 body: `timeout_ms` bounds each wait for the next frame of the stream, `total_ms` the whole stream including the reading, and either one cancels that stream only (kind `timed_out`, `std.net.31`). A connection failure, a `GOAWAY` that leaves the stream unprocessed, `RST_STREAM` from the server, or a malformed frame fails the next `read_bytes` with the kind `std.net.31` names (`closed`, `tls` or `protocol`) after the bytes already received have been read; a body is never completed with missing bytes. A response over the window sizes of `std.net.91` fails the stream with kind `protocol`. *(ADR 1377)*

```ail norun rules=std.net.90,std.net.91,std.net.92
use std.net

fn main() !
    # One HTTP/2 stream: the first bytes arrive before the body ends.
    b := net.open("GET", "https://example.test/video", net.options())?
    mut total := 0
    while true
        part := b.read_bytes(65536)?
        if part.len() == 0
            break
        total += part.len()
        if total > 1000000
            b.close()
            break
    print("{b.status} {total}")
```

**std.net.94** — `use std.net.psl` gives the Public Suffix List's view of a host name. `psl.public_suffix(host str) str` is the longest rule of the list that ends the name (`co.uk` for `www.example.co.uk`, `github.io` for `user.github.io`), with the list's wildcard (`*.x`) and exception (`!x`) rules; a name the list does not know has its last label as its suffix. `psl.site_of(host str) str` is the site (registrable domain): the suffix and one label more, or the name itself when it is a suffix, a single label or an IP address (an IPv6 literal, or four decimal parts, is its own site). The name is lowered, a trailing `.` dropped, and rules are matched in punycode, as a URL carries the host. Both are pure and have no effects. The list is embedded in `std/net/psl.ail`, generated by `tools/psl/gen_psl.py` from `publicsuffix.org` (Mozilla Public License 2.0, `NOTICE`), ICANN and private sections both; it is refreshed with the toolchain. The cookie jar's `SameSite` check (`std.net.23`) judges two hosts the same site by `psl.site_of`. *(ADR 1404)*

```ail rules=std.net.94
use std.net.psl

fn main()
    print(psl.site_of("www.example.co.uk"))        # example.co.uk
    print(psl.public_suffix("user.github.io"))     # github.io
    print(psl.site_of("user.github.io"))           # user.github.io
    print(psl.site_of("co.uk"))                    # co.uk
```

**std.net.95** — `preconnect(url str, opts Options) ! NetError` opens a connection to the origin of `url` and leaves it idle in the pool (`std.net.19`, `std.net.31`) without sending a request: the name lookup, the TCP connect (through `HTTPS_PROXY` or `HTTP_PROXY` when one applies, `std.net.30`), and for `https` the TLS handshake with ALPN, so the next request to the origin finds a connection ready. `opts` supplies `timeout_ms` and `connect_ms` as for a request; its other fields are not used. It returns when the connection is in the pool, or fails with the kinds a request fails with before its first byte. It does nothing when the pool already holds an idle connection for the origin. An HTTP/2 origin gets one connection, which later requests share; an HTTP/1.1 origin gets one idle connection. An unused connection leaves the pool after the pool's idle time. Every TCP socket the library opens or accepts has `TCP_NODELAY` set, and the HTTP/2 preface and first SETTINGS go out in one TLS record, so small writes are not held back for a delayed ACK. Requests that overlap to an origin that answered ALPN with `http/1.1` dial their connections side by side; for an origin not yet known only the first dials and the others wait for its answer, so that an HTTP/2 origin gets one connection. *(ADR 1441)*

```ail norun rules=std.net.95
use std.net

fn main() !
    # Open the connection while the program does other work.
    net.preconnect("https://example.test/", net.options())?
    r := net.get("https://example.test/")?
    print(r.status)
```

**std.net.96** — `c.send_file(fd int, offset int, count int) int ! NetError` writes `count` bytes of an open file to the connection `c`, starting at byte `offset` of the file, and returns how many it sent: `count`, or fewer when the file ends first (0 when `offset` is at or past the end). `fd` is a descriptor from `fs.fd_open(path, 0)` (`std.fs.45`); the call does not move or close it, so one descriptor can serve many requests and ranges. On a plain TCP connection the kernel copies the bytes from the file to the socket (`sendfile` on Linux and macOS, `TransmitFile` on Windows), so they never pass through the program's memory. On a TLS connection, and for a file the kernel can't send this way, the runtime reads the file in 64 KiB parts and writes each as `write_bytes` would; the result is the same bytes. A write that makes no progress for the connection's timeout fails with kind `timed_out`, as `write` does. A negative `offset` or `count` traps. *(ADR 1530, ADR 1507)*

```ail norun rules=std.net.96
use std.fs
use std.net

fn main() !
    l := net.listen("127.0.0.1:8080")?
    c := l.accept()?
    fd := fs.fd_open("index.html", 0)?
    m := fs.metadata("index.html")?
    size := m.size
    c.write("HTTP/1.1 200 OK\r\ncontent-length: {size}\r\n\r\n")?
    c.send_file(fd, 0, size)?
    fs.fd_close(fd)
    c.close()
```

**std.net.32** — Readiness sets: the server waits for its listener and its parked keep-alive connections (`std.net.22`) in an `epoll` set on Linux, a `kqueue` set on macOS and a completion port on Windows, so the cost of a wait does not grow with the number of idle connections. Nothing a program can observe changes: the same requests get the same answers in any order, a quiet connection holds up no other, and the deadlines of `std.net.10` and `std.net.22` still apply. A wait on a single connection (a client call, `read`) stays `poll`. If the system gives no set, the server falls back to a `poll` loop over its connections. The native runtime only. *(ADR 1009)*

```ail norun rules=std.net.32
use std.net

fn main() !
    srv := net.serve("127.0.0.1:0")?
    # Thousands of idle connections cost the next request nothing extra.
    ex := srv.accept()?
    ex.respond(net.Response(status: 200, headers: {}, body: "ok"))?
```

**std.net.33** — `use std.net.websocket` gives a WebSocket client and server (RFC 6455) over `net.Conn`, used as `websocket`. `connect(url str) WebSocket ! WsError` opens `ws://HOST[:PORT][/PATH][?QUERY]` (port 80) or `wss://...` (port 443, TLS 1.3 as `std.net.13`). It sends a random `Sec-WebSocket-Key` and succeeds only when the answer is `101` with `Upgrade: websocket`, `Connection: Upgrade` and the right `Sec-WebSocket-Accept` (the SHA-1 of the key and the RFC's GUID, base64); anything else fails with kind `Handshake`, a URL of another form, one with a space or control character, or a port outside 1 to 65535 with `BadUrl`. `ws.path` is the request target and `ws.headers` the response's headers, names in lower case. Every function has the effects `net` and `io`; `listen` and `Server.accept` also `net.serve` (`std.net.14`). *(ADR 1222)*

**std.net.34** — `listen(addr str) Server ! WsError` listens as `net.listen` does (`std.net.12`); `s.addr() str` and `s.close()` match `Listener`. `s.accept() WebSocket ! WsError` waits for a client and answers its handshake: `GET`, HTTP/1.1, `Upgrade: websocket`, a `Connection` that has `upgrade`, `Sec-WebSocket-Version: 13` and a key that is 16 bytes in base64. A request that is not one is answered `400` (`426` for another version) and the call fails with kind `Handshake`; the server is still listening, so call `accept` again. A client has 10 seconds to send its whole request, then `accept` fails with kind `TimedOut`. A server is plain `ws`: it does not run over `net.listen_tls` (`std.net.46`). On the accepted socket `ws.path` is the request target and `ws.headers` the request's headers, e.g. `origin`. *(ADR 1222)*

**std.net.35** — `ws.send_text(text str) ! WsError` and `ws.send_binary(data bytes) ! WsError` send one message in one frame. A client masks every frame with a fresh random 4-byte key; a server never masks. After a close, or once the connection failed, they fail with kind `Closed`. *(ADR 1222)*

**std.net.36** — Fragmentation (RFC 6455 5.4): `ws.send_text_parts(parts List[str])` and `ws.send_binary_parts(parts List[bytes])` send one message as one frame per part, the first with the message's opcode and the last with FIN; a part may be empty and the list must not be. `recv` joins the fragments of a message before it returns it. *(ADR 1222)*

**std.net.37** — `ws.ping(data bytes)` and `ws.pong(data bytes)` send a ping or an unsolicited pong of at most 125 bytes (more is kind `Protocol`). `recv` answers every ping it reads with a pong of the same data, and still returns it, so a program may count heartbeats. A control frame may arrive between the fragments of a message; `recv` returns it first and the whole message after it. *(ADR 1222)*

**std.net.38** — `ws.recv() Message ! WsError` waits for the next message: `struct Message { kind Kind, data bytes, code int, reason str }`, `kind` one of `Kind.Text`, `Binary`, `Close`, `Ping` and `Pong`. `m.text()` is `data` as text; for `Text` it is valid UTF-8 (anything else closes with 1007 and fails with kind `BadText`). For a `Close`, `code` is the peer's status code (1005 when it sent none) and `reason` its text; `recv` has already sent the answering close and closed the connection, and every later call fails with kind `Closed`. A read that waits longer than `ws.set_timeout(ms)` (default 30000, as `Conn.set_timeout`) fails with kind `TimedOut`. *(ADR 1222)*

**std.net.39** — `ws.close(code int, reason str)` sends a close frame (1000 is a normal close; 1005 sends no code; the reason is at most 123 bytes), waits for the peer's close while discarding what else arrives, until the timeout, and closes the connection. It never fails and may be called again. *(ADR 1222)*

**std.net.40** — A peer that breaks the protocol is answered with a close frame and the call fails. Code 1002, kind `Protocol`: reserved bits set, a reserved opcode, a control frame that is fragmented or has more than 125 bytes, a continuation with no message to continue, a new message inside a fragmented one, a frame from a client that is not masked or from a server that is, a length with the top bit set, a close payload of 1 byte, or a close code outside 1000 to 1003, 1007 to 1014 and 3000 to 4999. Code 1009, kind `TooBig`: a frame or message of more than `max_size` bytes, set with `ws.set_max_size(n)` (default 16 MiB). Code 1007, kind `BadText`: std.net.38. *(ADR 1222)*

**std.net.41** — A failure is `error struct WsError { kind WsKind, message str }`; `WsKind` is `BadUrl`, `Handshake`, `Protocol`, `TooBig`, `BadText`, `Closed` (the connection is closed, the peer went away, or the server was closed), `TimedOut` or `Net` (connecting, TLS, reading or writing failed). A `WebSocket` is used from one task at a time, as a `Conn` is. Not supported: subprotocols, and extensions other than `permessage-deflate` (`std.net.51`, `std.net.52`). *(ADR 1222)*

**std.net.46** — `serve_tls(addr str, cert str, key str) Server ! NetError`
and `listen_tls(addr str, cert str, key str) Listener ! NetError` are `serve`
and `listen` (`std.net.9`, `std.net.12`) over TLS 1.3. `cert` is a PEM file
of the certificate chain, the server's own certificate first; `key` is a PEM
file of its unencrypted private key: ECDSA P-256 (`PRIVATE KEY` or `EC PRIVATE
KEY`) or RSA of 2048 to 8192 bits (`PRIVATE KEY` or `RSA PRIVATE KEY`), whose
numbers fit each other (`p * q = n`, parts no longer than `n`, an odd public
exponent equal to the certificate's, and a private operation the public key
undoes; otherwise the key is malformed or not the certificate's). Both
files are read once, before listening; a file that can't be read, holds no
certificate or key, holds an encrypted key or another kind of key, or a key
that is not the first certificate's fails with kind `tls` and a message
naming the file and the cause. On a `Server` the handshake runs inside
`accept` between other connections' requests: a flight of the client's that is
still arriving parks its connection, and must be complete within 10 seconds.
On a `Listener` each flight must be complete within 10 seconds however the
client splits it. The requests and answers
are those of `std.net.9-11` and `std.net.22`; on a `Listener`, `accept`
returns a `Conn` (`std.net.12`) after a finished handshake. A client whose
handshake fails is told why with an alert and dropped, and `accept` waits for
the next one; a client that sends plain HTTP gets a plain-text `400`. Both
have the effects `net`, `net.serve`, `io` and `fs` (`std.net.14`). The
server's certificate is not checked: its dates and names are the clients'
concern. *(ADR 1237)*

**std.net.47** — The server speaks TLS 1.3 only (RFC 8446), with the
client's choice among TLS_CHACHA20_POLY1305_SHA256, TLS_AES_128_GCM_SHA256 and
TLS_AES_256_GCM_SHA384, key exchange over X25519 when the client lists it and
else secp256r1 (P-256), with a HelloRetryRequest when the client listed the group
without a key share, and CertificateVerify by
ECDSA P-256 with SHA-256 (deterministic nonces, RFC 6979) or RSASSA-PSS with
SHA-256, SHA-384 or SHA-512. A client that offers only TLS 1.2 or older (on a listener that hasn't allowed
TLS 1.2), none of these suites, neither group or none of these signature schemes gets an alert
and is dropped. A listener may hold several certificates, picked by the name
the client asks for (`std.net.97`), and resumes sessions from its own
tickets (`std.net.98`), may allow TLS 1.2 (`std.net.99`), answers ACME TLS-ALPN-01
challenges (`std.net.100`), staples OCSP responses (`std.net.101`), and
may ask clients for certificates (`std.net.102`). There is no
early data and no client certificate. The signing code is AIL's own and unaudited; its private-key
operations do not branch on the key. *(ADR 1237, ADR 1799)*

**std.net.48** — `use std.net.http` gives `http.serve_tls(addr str, cert str,
key str, handler fn(net.Request) net.Response) ! net.NetError | Trapped` and
`r.serve_tls(addr, cert, key)` on a `Router`: `serve` and `Router.serve`
(`std.net.18`, `http.route.4`) over `net.serve_tls`. A client offering ALPN
protocols gets `http/1.1`; one offering protocols without `http/1.1` gets
the alert `no_application_protocol`. *(ADR 1237)*

**std.net.49** — `listen_tls_alpn(addr str, cert str, key str, protocols
List[str]) Listener ! NetError` is `listen_tls` choosing an application
protocol by ALPN (RFC 7301): the first of `protocols` the client offers. A
client that offers protocols but none of these gets the alert
`no_application_protocol`; one that offers none is accepted with none. A
protocol name that is empty or longer than 255 bytes fails with kind
`bad_request`. `c.alpn() str` on a `Conn` is the protocol agreed, or `""`
(none agreed, or not TLS). *(ADR 1237)*

```ail norun rules=std.net.46,std.net.47,std.net.48
use std.net.http

fn hello(r net.Request) net.Response
    http.text(200, "hello {r.path}")

fn main() ! net.NetError | Trapped
    http.serve_tls("0.0.0.0:8443", "cert.pem", "key.pem", hello)?
```

```ail norun rules=std.net.46,std.net.49
use std.net

fn main() ! net.NetError
    l := net.listen_tls_alpn("127.0.0.1:0", "cert.pem", "key.pem", ["h2", "http/1.1"])?
    c := l.accept()?
    print("agreed on `{c.alpn()}`")
    line := c.read_line()? else "none"
    c.write("echo {line}\n")?
    c.close()
```

**std.net.97** — Certificates from text, one listener for many names. `listen_tls_certs(addr str, certs List[TlsCert], protocols List[str]) Listener ! NetError` is `listen_tls_alpn` (`std.net.49`) with any number of certificates, where `struct TlsCert { cert str, key str }` holds a certificate chain and its private key as PEM text, of the kinds `std.net.46` takes; each handshake answers with one pair, picked by the host name the client sent in its `server_name` extension (SNI, RFC 6066), compared without case and without a final dot:

1. the first pair whose certificate lists that exact name among its DNS subject alternative names;
2. else the first whose wildcard name (`*.example.com`) covers it, which matches one label only;
3. else the first pair in the list, which is also the answer to a client that sent no name.

At each of these steps a pair whose key makes a signature the client accepts comes before one that doesn't, so an ECDSA and an RSA certificate for the same names serve clients of both kinds. A name of more than 255 bytes, or with a byte that isn't printable ASCII, is refused with the alert `illegal_parameter`. `l.set_certs(certs List[TlsCert]) ! NetError` replaces the listener's pairs: handshakes that start afterwards use the new list, and those under way finish with the pairs they began with, so certificates can be renewed without closing the listener. It loads every pair before changing anything, so a pair that fails leaves the old list in place. `c.server_name() str` on a `Conn` from a TLS listener is the name the client asked for, in lower case, or `""` when it sent none or the connection is not a server's TLS connection. An empty `certs` fails with kind `bad_request`; a pair that can't be used fails with kind `tls`, naming it as `certs[I].cert` or `certs[I].key` with the causes of `std.net.46`. `listen_tls_certs` reads no files, so it has the effects of `listen` (`std.net.14`); `listen_tls`, `listen_tls_alpn` and `serve_tls` keep one pair and read it from files. *(ADR 1531)*

```ail norun rules=std.net.97
use std.fs
use std.net

fn pair(name str) net.TlsCert ! fs.IoError
    net.TlsCert(cert: fs.read_text("{name}.pem")?, key: fs.read_text("{name}.key")?)

fn main() !
    certs := [pair("example.com")?, pair("wildcard.example.net")?]
    l := net.listen_tls_certs("0.0.0.0:8443", certs, ["http/1.1"])?
    c := l.accept()?
    print("the client asked for `{c.server_name()}`")
    # Later, after a renewal:
    l.set_certs([pair("example.com")?, pair("wildcard.example.net")?])?
```

**std.net.114** — `l.start_tls(certs List[TlsCert], protocols List[str]) ! NetError` makes the plain listener `l` a TLS listener, as if `listen_tls_certs` (std.net.97) had opened it with `certs` and `protocols`: every `accept` from then on runs the TLS handshake. It serves a listener from `listen_with` (std.net.103), so a TLS port can share its port, set its backlog, or adopt an inherited descriptor. It fails with kind `bad_request` on a listener that already speaks TLS (`set_certs` changes its certificates) and for an empty `certs`, with kind `tls` for a pair that does not load, and with kind `closed` on a closed listener; on a failure the listener stays as it was. *(ADR 1511)*

```ail norun rules=std.net.114
use std.fs
use std.net

fn main() !
    l := net.listen("0.0.0.0:443")?                            # or `listen_with`, std.net.103
    l.start_tls([net.TlsCert(cert: fs.read_text("site.pem")?, key: fs.read_text("site.key")?)], ["h2", "http/1.1"])?
    c := l.accept()?
    print(c.alpn())
```

**std.net.120** — `l.defer_handshake(on bool) ! NetError` makes `accept` on the TLS listener `l` return each connection before its TLS handshake when `on` is true, so the program can read what a load balancer sends in clear text first (a PROXY protocol v1 or v2 header) and then run the handshake with `handshake` (std.net.121). The connection keeps the listener's certificate set as it is at the `accept`, with its server-name choice, ALPN list, `allow_tls12`, `tls_suites`, `verify_clients`, OCSP responses, session tickets and on-demand names. Until its handshake the connection reads and writes plain bytes. `false` goes back to handshakes inside `accept`. It fails with kind `bad_request` on a listener without TLS and kind `closed` on a closed listener. *(ADR 1553)*

**std.net.121** — `c.handshake(rest bytes) ! NetError` runs the server TLS handshake on a connection that a listener with `defer_handshake(true)` accepted. The handshake reads `rest` first (bytes the program read that belong to TLS, such as the part of the ClientHello a read took along with a PROXY header), then the bytes still in the connection's buffer after a `read_line` or `read`, then the socket. It takes up to 10 seconds, as the handshake in `accept` does; the connection's own timeout applies again afterwards. A failure answers the client with an alert (an HTTP 400 to a client that did not speak TLS), closes the connection and fails with kind `tls`, or kind `timed_out` when the client stops sending. It fails with kind `bad_request`, leaving the connection as it was, on a connection from any other listener, on a second call, or when `rest` and the buffered bytes are over 65536 bytes together. *(ADR 1553)*

```ail norun rules=std.net.120,std.net.121
use std.fs
use std.net

fn main() !
    l := net.listen("0.0.0.0:443")?
    l.start_tls([net.TlsCert(cert: fs.read_text("site.pem")?, key: fs.read_text("site.key")?)], ["h2", "http/1.1"])?
    l.defer_handshake(true)?
    c := l.accept()?
    header := c.read_line()? else ""      # PROXY TCP4 192.0.2.1 198.51.100.2 51000 443
    c.handshake(b"")?                      # the ClientHello bytes read with the line stay in the buffer
    print("{header} alpn={c.alpn()}")
```

**std.net.98** — Session resumption on the TLS server (RFC 8446 section 2.2). After each full handshake a TLS listener sends the client one session ticket: the session's suite, its pre-shared key, its server name and the time it was issued, sealed with AES-256-GCM under the listener's ticket key. A client that offers the ticket back (`pre_shared_key` with `psk_dhe_ke`) gets a resumed handshake: no Certificate and no CertificateVerify, and a fresh X25519 exchange, so a stolen ticket key does not expose past sessions' traffic. The server keeps no session cache. A ticket is accepted only on the first ClientHello (not after a HelloRetryRequest), for up to 7200 seconds after it was issued, for the same cipher suite and the same server name; otherwise the handshake is a full one, as it is for a client that offers no ticket. A ticket whose binder doesn't verify fails the handshake with the alert `decrypt_error`. Early data (0-RTT) is never accepted. The ticket key is 32 random bytes made when the listener opens, kept by `set_certs` (`std.net.97`), and never leaves the process, so tickets from one process are not accepted by another. `c.resumed() bool` on a `Conn` from a TLS listener says whether its handshake resumed a session; it is `false` on any other connection. The client side is `std.tls.5`. *(ADR 1532)*

```ail norun rules=std.net.98
use std.net

fn main() !
    l := net.listen_tls("0.0.0.0:8443", "cert.pem", "key.pem")?
    while true
        c := l.accept()?
        how := if c.resumed() then "resumed" else "full"
        print("{c.peer()}: {how} handshake")
        c.close()
```

**std.net.99** — TLS 1.2 on a TLS listener, for clients that don't speak TLS 1.3. `l.allow_tls12(on bool) ! NetError` on a `Listener` from `listen_tls`, `listen_tls_alpn` or `listen_tls_certs` lets handshakes that start afterwards use TLS 1.2 (RFC 5246) when the client offers no TLS 1.3; it fails with kind `bad_request` on a listener without TLS; off by default, so a listener speaks TLS 1.3 only (`std.net.47`) until a program asks. The TLS 1.2 handshake takes only ephemeral ECDH, over X25519 or else secp256r1, with an AEAD: `TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256`, `..._AES_256_GCM_SHA384` and `..._CHACHA20_POLY1305_SHA256` for an ECDSA key, and the same three `TLS_ECDHE_RSA_...` suites for an RSA key, in the client's order of preference. The ServerKeyExchange is signed with ECDSA P-256 and SHA-256, or for RSA with RSA-PSS when the client offers it and else PKCS#1 v1.5 with SHA-256, SHA-384 or SHA-512; the certificate is picked as in `std.net.97`. The extended master secret (RFC 7627) is used when the client offers it, `renegotiation_info` (RFC 5746) is answered, and the server random carries the TLS 1.3 downgrade marker (RFC 8446 section 4.1.3). A client offering only TLS 1.1 or older, none of these suites or groups, or no `signature_algorithms` gets an alert and is dropped. There is no static RSA key exchange, no CBC suite, no renegotiation (a request for it ends the connection), no session resumption and no client certificate. `c.tls_version() str` is `"1.3"` or `"1.2"` on a TLS connection and `""` on any other. *(ADR 1533)*

```ail norun rules=std.net.99
use std.net

fn main() !
    l := net.listen_tls("0.0.0.0:8443", "cert.pem", "key.pem")?
    l.allow_tls12(true)?
    c := l.accept()?
    print("TLS {c.tls_version()}")
    c.close()
```

**std.net.100** — ACME TLS-ALPN-01 challenge certificates (RFC 8737). A pair in a TLS listener's certificates (`std.net.97`) whose certificate carries the critical `acmeIdentifier` extension (OID 1.3.6.1.5.5.7.1.31, a 32-byte digest) is a challenge pair. A handshake whose ALPN list is `acme-tls/1` alone gets the challenge pair whose DNS names include the requested server name exactly (no wildcard), agrees `acme-tls/1` whatever the listener's own protocols are, and is never resumed from a ticket; with no such pair it gets the `no_application_protocol` alert. Every other handshake picks from the other pairs as `std.net.97` says, and gets a challenge pair only when the set holds nothing else. A program answering a challenge adds the pair with `l.set_certs` and removes it the same way once the certificate authority has validated. AIL's TLS client refuses a challenge certificate from a server, with kind `tls`. *(ADR 1534)*

```ail norun rules=std.net.100
use std.fs
use std.net

fn main() !
    site := net.TlsCert(cert: fs.read_text("site.pem")?, key: fs.read_text("site.key")?)
    challenge := net.TlsCert(cert: fs.read_text("acme.pem")?, key: fs.read_text("acme.key")?)
    l := net.listen_tls_certs("0.0.0.0:443", [site], ["h2", "http/1.1"])?
    l.set_certs([site, challenge])?
    c := l.accept()?
    print("{c.server_name()} {c.alpn()}")
    c.close()
```

**std.net.101** — OCSP stapling (RFC 6066 section 8, RFC 8446 section 4.4.2.1). `l.set_ocsp(i int, response bytes) ! NetError` gives the pair `certs[i]` of a TLS listener's certificates (`std.net.97`) a DER OCSP response (RFC 6960), which handshakes that start afterwards send to a client that asks for one with `status_request`: in the leaf's certificate entry over TLS 1.3, in a CertificateStatus message over TLS 1.2 (`std.net.99`). Clients that don't ask get nothing extra. Empty `response` stops stapling. It fails with kind `bad_request` when the listener has no TLS or no `certs[i]`, or when the response is not a successful basic response with a good status for that certificate's serial number, is not yet valid, or is past its `nextUpdate`, more than 1 MiB, or can't be parsed; the message says which. Its signature is not checked: the client does that. `set_certs` replaces the pairs, and with them their responses. A program fetches a fresh response before `nextUpdate` and sets it again. *(ADR 1535)*

```ail norun rules=std.net.101
use std.fs
use std.net

fn main() !
    site := net.TlsCert(cert: fs.read_text("site.pem")?, key: fs.read_text("site.key")?)
    l := net.listen_tls_certs("0.0.0.0:443", [site], ["h2", "http/1.1"])?
    l.set_ocsp(0, fs.read_bytes("site.ocsp")?)?
    c := l.accept()?
    c.close()
```

**std.net.102** — Client certificates on a TLS listener (mutual TLS). `l.verify_clients(roots str, required bool) ! NetError` makes handshakes that start afterwards ask the client for a certificate (CertificateRequest, RFC 8446 section 4.3.2, RFC 5246 section 7.4.4) and check the one it sends against `roots`, PEM text of the certificates trusted for clients: a chain to one of them, the dates, digital-signature key usage, the client-auth (or any) extended key usage (which a CA of the chain that names extended key usages must allow too) and name constraints as in `std.net.5`, and the client's CertificateVerify signature (ECDSA P-256 or P-384, RSA-PSS, and over TLS 1.2 also RSA PKCS#1 v1.5). A bad certificate ends the handshake with `bad_certificate`; a client that sends none is refused when `required` (`certificate_required`, or `handshake_failure` over TLS 1.2) and let in without one otherwise. Empty `roots` stop asking. It fails with kind `bad_request` when the listener has no TLS or `roots` hold no certificate. On a server's TLS connection `c.client_cert() bytes` is the DER certificate the client presented and `c.client_name() str` the common name of its subject, empty when it presented none. A listener that asks for client certificates issues no session tickets and resumes no sessions (`std.net.98`), so every connection presents its certificate. `set_certs`, `set_ocsp` and `allow_tls12` keep the setting. *(ADR 1536)*

```ail norun rules=std.net.102
use std.fs
use std.net

fn main() !
    l := net.listen_tls("0.0.0.0:8443", "cert.pem", "key.pem")?
    l.verify_clients(fs.read_text("clients-ca.pem")?, true)?
    c := l.accept()?
    print("hello {c.client_name()}")
    c.close()
```

**std.net.104** — `l.tls_suites(names List[str]) ! NetError` on a TLS listener sets the cipher suites that handshakes starting afterwards accept, in the server's order of preference. Each name is an IANA name (`TLS_AES_256_GCM_SHA384`, `TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256`) or, for TLS 1.2, the OpenSSL name (`ECDHE-ECDSA-AES128-GCM-SHA256`) of a suite of `std.net.47` or `std.net.99`; the handshake picks the first listed suite the client offers (for TLS 1.2, the first for the key the certificate choice gave), whatever the client's own order, and ends with `handshake_failure` when the client offers none of them. A version none of whose suites is listed keeps all of them, in the client's order, so a list of TLS 1.2 suites leaves TLS 1.3 as it was. It fails with kind `bad_request`, changing nothing, on a listener without TLS, an empty list, a name that isn't one of these suites, or a name given twice. `set_certs`, `set_ocsp`, `allow_tls12` and `verify_clients` keep the setting, and a second call replaces it. *(ADR 1503)*

```ail norun rules=std.net.104
use std.net

fn main() !
    l := net.listen_tls("0.0.0.0:8443", "cert.pem", "key.pem")?
    l.allow_tls12(true)?
    l.tls_suites(["TLS_AES_256_GCM_SHA384", "TLS_CHACHA20_POLY1305_SHA256", "ECDHE-ECDSA-AES256-GCM-SHA384"])?
    c := l.accept()?
    c.close()
```

**std.net.105** — `net.quic_tls(l Listener, protocols List[str], params bytes) QuicTls ! NetError` starts the server side of a QUIC connection's TLS 1.3 handshake (RFC 9001 section 4), which carries handshake messages in CRYPTO frames with no TLS records. It answers with `l`'s certificate set as it is at the call (`std.net.97`, picked by SNI), `l`'s `tls_suites` order (`std.net.104`) and client-certificate setting (`std.net.102`), so a TLS port and its QUIC port serve the same certificates and `set_certs` reaches handshakes that start afterwards. It chooses among `protocols` by ALPN and sends `params`, the encoded QUIC transport parameters, in the quic_transport_parameters extension. It fails with kind `bad_request` when `l` has no TLS, `protocols` is empty or a protocol name is not 1 to 255 bytes, or `params` is over 65000 bytes. TLS 1.2 never applies. After the handshake the server issues one session ticket at level 3 (`std.net.125`), and early data is accepted only as `std.net.126` allows. *(ADR 1505, ADR 1555)*

**std.net.106** — On a `QuicTls` `q`, `q.feed(level int, data bytes) ! NetError` takes the CRYPTO bytes the client sent at `level` (0 Initial, 2 Handshake), in order and in pieces of any size, and runs the handshake as far as they allow. `q.take(level int) bytes` gives the CRYPTO bytes to send at a level since the last `take` (the ServerHello or HelloRetryRequest at 0, the rest at 2); `q.secret(level int, write bool) bytes` is the traffic secret of level 2 or 3 (1-RTT), the server's when `write` and the client's otherwise, empty until the handshake has made it; QUIC derives packet keys from it with `crypto.hkdf_expand_label` (`std.crypto.14`) using `q.suite()`, the TLS 1.3 suite name, empty before the ClientHello. `q.done()` is true once the client's Finished has verified; `q.peer_params()` is the client's transport parameters, `q.alpn()` the agreed protocol and `q.server_name()` the SNI name. Data at a level the handshake isn't at, or after it is done, is a failure. *(ADR 1505)*

**std.net.107** — A QUIC handshake fails, with kind `tls`, on the TLS failures of `std.net.47` and when the client sends a legacy session id, offers no TLS 1.3, sends no quic_transport_parameters extension, or agrees no application protocol (RFC 9001 sections 8.1-8.4). After a failure every `feed` fails and `q.alert() int` is the TLS alert, which the program sends as the QUIC CONNECTION_CLOSE error code 0x100 plus the alert (RFC 9001 section 4.8); it is 0 otherwise. `q.close()` forgets the handshake. *(ADR 1505)*

```ail norun rules=std.net.105,std.net.106,std.net.107
use std.net

fn main() !
    l := net.listen_tls("0.0.0.0:443", "cert.pem", "key.pem")?
    q := net.quic_tls(l, ["h3"], b"\x04\x04\x80\x10\x00\x00")?
    q.feed(0, b"")?                       # the CRYPTO bytes of the client's Initial packets
    hello := q.take(0)                    # to send in the server's Initial packets
    keys := q.secret(2, true)             # Handshake keys, with q.suite()
    print("{hello.len()} {keys.len()} {q.done()} {q.alert()}")
    q.close()
```

**std.net.122** — `net.quic_tls_client(host str, opts TlsOptions, params bytes) QuicTls ! NetError` starts the client side of a QUIC connection's TLS 1.3 handshake (RFC 9001 section 4), with no TLS records, for the server `host`. `opts` are `connect_tls_with`'s (`std.net.112`): the roots, `verify`, `server_name` (the SNI and the name checked; `host` when empty), a client certificate sent when the server asks, and `alpn`, which must name at least one protocol. `params`, the encoded QUIC transport parameters, go in the quic_transport_parameters extension. The ClientHello offers TLS 1.3 only, has no legacy session id, and is ready to take at level 0 when the call returns. It fails with kind `bad_request` for an empty or malformed `host`, an empty `alpn`, `opts` that `connect_tls_with` refuses, or `params` over 65000 bytes, and with kind `tls` for a client certificate that does not load. No session is resumed and no early data is sent. *(ADR 1554)*

**std.net.123** — On a client `QuicTls` `q`, `q.take(level)` gives the CRYPTO bytes to send (the ClientHello, and a second one after a HelloRetryRequest, at 0; the client's Certificate, CertificateVerify and Finished at 2) and `q.feed(level, data)` takes the server's (the ServerHello at 0, EncryptedExtensions to Finished at 2, post-handshake messages at 3), in order and in pieces of any size. `q.secret(level, write)` is the client's secret when `write` and the server's otherwise; the Handshake secrets (level 2) appear after the ServerHello, the 1-RTT ones (level 3) after the server's Finished. `q.done()` is true once the server's Finished has verified and the client's Finished is ready to take; `q.peer_params()` is the server's transport parameters, `q.alpn()` the agreed protocol and `q.suite()` the suite; `q.server_name()` is empty. A NewSessionTicket at level 3 is accepted and not kept. *(ADR 1554)*

**std.net.124** — A client QUIC handshake fails, with kind `tls`, on the server's certificate failing the checks of `connect_tls_with`, a signature or Finished that does not verify, a malformed message, data at a level the handshake isn't at or past the end of a level's messages (the ServerHello at 0, the Finished at 2), a second HelloRetryRequest, a group other than X25519 or secp256r1, an EncryptedExtensions with no agreed protocol (no_application_protocol) or no quic_transport_parameters extension (missing_extension), and any post-handshake message other than NewSessionTicket (a KeyUpdate is not allowed in QUIC). After a failure every `feed` fails and `q.alert()` is the TLS alert the message names (bad_certificate, 42, for a certificate failure that names none; internal_error, 80, otherwise). *(ADR 1554)*

```ail norun rules=std.net.122,std.net.123,std.net.124
use std.net

fn main() !
    mut o := net.tls_options()
    o.alpn = ["h3"]
    mut q := net.quic_tls_client("backend.internal", o, b"\x0f\x00")?
    hello := q.take(0)                 # Initial CRYPTO frames
    print(hello.len())
    # q.feed(0, server_hello)?; q.feed(2, handshake_crypto)?; q.take(2) is the client's Finished
    print(q.done())
```

**std.net.125** — Session tickets on a server `QuicTls` (RFC 9001 section 4.6). After the client's Finished verifies, `q.take(3)` gives one NewSessionTicket for the 1-RTT level, sealed with the listener's ticket key as on TCP (`std.net.98`: suite, server name, lifetime 7200 seconds), with the agreed protocol and the bytes of `q.set_ticket_data(data bytes) ! NetError`, called before the handshake is done (up to 4096 bytes, else kind `bad_request`). A ClientHello offering such a ticket resumes under the rules of `std.net.98`; a TCP ticket does not resume a QUIC handshake, nor the reverse. `q.resumed() bool` says whether the handshake resumed, and `q.ticket_data() bytes` is the ticket's data then (empty otherwise), so the program can check the transport parameters it remembered (RFC 9000 section 7.4.1); a resumed handshake's own ticket carries only what `set_ticket_data` set on it. No ticket is issued where the listener verifies client certificates. *(ADR 1555)*

**std.net.126** — `q.allow_early_data(on bool) ! NetError` on a server `QuicTls`, before the ClientHello is fed, lets early data (0-RTT) in: the handshake's ticket carries early_data with max_early_data_size 0xffffffff (RFC 9001 section 4.6.1), and a ClientHello asking for early data gets it when it resumes a ticket that allowed it, the protocol agreed is the ticket's, the ticket has not been used for early data before (`std.net.127`), and no HelloRetryRequest came first. Then the EncryptedExtensions carry early_data, `q.early() bool` is true and `q.secret(1, false)` is the client's early traffic secret, which decrypts the client's 0-RTT packets; otherwise `q.early()` is false, the secret is empty, and 0-RTT packets are to be dropped. Early data can be replayed by an attacker across connections, so a program answers only requests that are safe to repeat from it. On a client handle the call fails with kind `bad_request`, as `set_ticket_data` does. *(ADR 1555)*

**std.net.127** — Each ticket is good for early data once (RFC 8446 section 8.1). The tickets used so are remembered per ticket key, so across every `QuicTls` of a listener, until they expire, in a table of 65536 entries made on the first early data; a ticket seen before, or one the table has no room for, gets a 1-RTT handshake instead. The table is in memory: a restarted process does not remember it, but it also has a new ticket key, so its old tickets do not resume. *(ADR 1555)*

```ail norun rules=std.net.125,std.net.126,std.net.127
use std.net

fn main() !
    l := net.listen("0.0.0.0:443")?
    mut q := net.quic_tls(l, ["h3"], b"")?
    q.allow_early_data(true)?
    q.set_ticket_data(b"limits v1")?
    # ... feed the client's CRYPTO bytes; once q.early(), q.secret(1, false) opens 0-RTT packets
    print("resumed={q.resumed()} early={q.early()} data={q.ticket_data().len()}")
```

**std.net.115** — `l.on_demand(wait_ms int) ! NetError` makes a TLS listener get certificates on demand: a handshake whose server name (SNI) no pair of `l` covers, by exact or wildcard name, queues the name and waits up to `wait_ms` (1 to 60000) for the program to add a pair that covers it with `set_certs` (std.net.97), then answers with it. A handshake still uncovered when the wait ends, or one that sent no name, goes on with the pair std.net.97 picks. The wait runs in the `accept` that runs the handshake, so a server with on-demand names accepts from several tasks. The setting survives `set_certs`. It fails with kind `bad_request` on a listener without TLS or for a wait out of range. *(ADR 1512)*

**std.net.116** — `l.unknown_name(ms int) str? ! NetError` gives the next name a handshake queued (std.net.115), lower case, waiting up to `ms` for one (0 does not wait), and `none` when none came. A name waits in the queue once, but is queued again by a later handshake once taken, so a program that is still fetching a certificate may see it twice. The program decides whether a name is allowed (Caddy's `ask`) and how its certificate is got. It fails with kind `bad_request` before `on_demand` and kind `closed` on a closed listener. *(ADR 1512)*

```ail norun rules=std.net.115,std.net.116
use std.fs
use std.net

fn issue(l net.Listener, first net.TlsCert) !
    mut certs := [first]
    while true
        name := l.unknown_name(60000)? else continue
        if fs.exists("certs/{name}.pem")                        # an allowed name with a certificate
            certs.push(net.TlsCert(cert: fs.read_text("certs/{name}.pem")?, key: fs.read_text("certs/{name}.key")?))
            l.set_certs(certs)?

fn main() !
    first := net.TlsCert(cert: fs.read_text("default.pem")?, key: fs.read_text("default.key")?)
    l := net.listen_tls_certs("0.0.0.0:443", [first], ["http/1.1"])?
    l.on_demand(10000)?
    t := spawn issue(l, first)
    c := l.accept()?
    print(c.server_name())
    c.close()
    t.wait()?
```

**std.net.50** — `c.start_tls(host str) ! NetError` runs the TLS 1.3 client handshake of `std.net.13`, for `host`, over a `Conn` that was opened in the clear, and makes the connection read and write the decrypted stream from then on; it is the upgrade of SMTP `STARTTLS` and its kin. The certificate rules are `std.net.5`'s. It fails with kind `protocol` when bytes were read from the connection and not yet used (nothing the peer sent in the clear may be taken as part of the session), with kind `other` when the connection already uses TLS, with kind `closed` on a closed connection, and with kind `tls` (or the transport's kind) when the handshake fails; after a failed handshake the connection is only fit to `close`. A program that reads with `read_line` should read the reply that precedes the upgrade and nothing more. *(ADR 1262)*

```ail rules=std.net.50
use std.net

fn main() !
    l := net.listen("127.0.0.1:0")?
    port := (l.addr().split(":").last() else "0").to_int() else 0
    c := net.connect("127.0.0.1", port)?
    c.close()
    c.start_tls("localhost") else err
        print("start_tls failed: {err.message.len() > 0}")
    l.close()
```

**std.net.51** — `websocket.upgrade_deflate(conn, method, path, headers)` is `upgrade` that also agrees `permessage-deflate` (RFC 7692) when the client offers it with parameters among `server_no_context_takeover`, `client_no_context_takeover`, `client_max_window_bits` and `server_max_window_bits`; an offer of `server_max_window_bits` other than 15 is passed over (`std.net.52`), and one of 15 is repeated in the answer. Details: [below](#more-on-stdnet51). *(ADR 1292)*

**std.net.52** — On a socket that agreed `permessage-deflate` (`std.net.51`), `send_text` and `send_binary` send each message compressed: one frame with RSV1 set whose payload is `compress.deflate_flush` (`std.compress.17`) of the message with the last four bytes (`00 00 ff ff`) cut (RFC 7692 7.2.1). Details: [below](#more-on-stdnet52). *(ADR 1292)*

```ail rules=std.net.51,std.net.52
use std.compress
use std.net
use std.net.http
use std.net.websocket

fn zip(req http.Req, conn net.Conn)
    mut ws := websocket.upgrade_deflate(conn, req.method, req.path, req.headers) else err
        return
    while true
        m := ws.recv() else err
            return
        if m.kind == websocket.Kind.Text
            ws.send_text(m.text()) else err
                return
        else
            return

fn serve_routes(r http.Router, srv net.Server) ! Trapped
    r.run(srv)?

fn take(c net.Conn, n int) bytes ! net.NetError
    mut out := b""
    while out.len() < n
        out = out + c.read_bytes(n - out.len())?
    out

fn main() !
    mut r := http.router()
    r.upgrade("/zip", zip)
    srv := net.serve("127.0.0.1:0")?
    t := spawn serve_routes(r, srv)
    parts := srv.addr().split(":")
    d := net.connect(parts[0], parts[1].to_int() else 0)?
    d.write("GET /zip HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Extensions: permessage-deflate; client_max_window_bits\r\n\r\n")?
    while true
        got := d.read_line()?
        line := got else break
        text := line.trim()
        if text == ""
            break
        if text.to_lower().starts_with("sec-websocket-extensions")
            print(text)
    # a masked, compressed "Hello" (RFC 7692 7.2.3.1); the reply is RSV1 and one deflate stream
    d.write_bytes(bytes.from_hex("c18700000000f248cdc9c90700") else b"")?
    head := take(d, 2)?
    print("frame {head[0].to_int()}")
    part := take(d, head[1].to_int())?
    sync := bytes.from_hex("0000ffff") else b""
    print((compress.inflate(part + sync + b"\x03\x00") else b"").text())
    d.write_bytes(bytes.from_hex("88820000000003e8") else b"")?
    d.close()
    srv.close()
    t.wait()?
```

**std.net.128** — `ex.client_gone() bool` says whether nobody waits for an exchange's answer any more: the client closed its connection (or its sending half, which HTTP clients do only when they leave) or it was reset, or the exchange was already answered. It returns at once and takes nothing off the connection, so a server with long answers can ask between steps of its work and drop a request whose client left. While the client has sent bytes past the request (more data, or the closing alert of a TLS connection) the end behind them is not seen and the answer is false.

```ail norun rules=std.net.128
use std.net

fn answer(ex net.Exchange) ! net.NetError
    mut sum := 0
    for part in 0..1000
        if ex.client_gone()
            return
        sum += part
    ex.respond(net.Response(status: 200, headers: {}, body: "{sum}"))?

fn main() !
    srv := net.serve("127.0.0.1:8080")?
    while true
        answer(srv.accept()?)?
```

**std.net.53** — `ex.hijack() net.Conn ! NetError` gives the caller the connection of a request taken with `srv.accept()` and not yet answered. Details: [below](#more-on-stdnet53). *(ADR 1280)*

```ail rules=std.net.33,std.net.34,std.net.35,std.net.36,std.net.37,std.net.38,std.net.39,std.net.40,std.net.41
use std.net
use std.net.websocket

fn echo(srv websocket.Server)
    mut ws := srv.accept() else err
        return
    while true
        m := ws.recv() else err
            return
        if m.kind == websocket.Kind.Text
            ws.send_text("echo:{m.text()}") else err
                return
        elif m.kind == websocket.Kind.Close
            return

fn main() !
    srv := websocket.listen("127.0.0.1:0")?
    t := spawn echo(srv)
    mut ws := websocket.connect("ws://{srv.addr()}/chat")?
    ws.send_text("hello")?
    print(ws.recv()?.text())                       # echo:hello
    ws.send_text_parts(["he", "llo"])?
    print(ws.recv()?.text())                       # echo:hello
    ws.ping(b"hi")?
    print(ws.recv()?.data.text())                  # hi (the pong)
    ws.close(1000, "done")
    srv.close()
    t.wait()?
```

**std.net.60** — `use std.net.grpc` gives the gRPC protocol layer (used as `grpc`): status codes, metadata, message framing, deadlines and the header blocks of a call. The pure functions have no effects. A message body is `bytes`; the module never looks inside one. *(ADR 1286)*

**std.net.61** — `enum Code` has the 17 gRPC codes (`Ok`, `Cancelled`, `Unknown`, `InvalidArgument`, `DeadlineExceeded`, `NotFound`, `AlreadyExists`, `PermissionDenied`, `ResourceExhausted`, `FailedPrecondition`, `Aborted`, `OutOfRange`, `Unimplemented`, `Internal`, `Unavailable`, `DataLoss`, `Unauthenticated`). Details: [below](#more-on-stdnet61). *(ADR 1286)*

**std.net.62** — `metadata()` is an ordered list of `Pair { name, value }`; `add` lower-cases the name and a name may repeat. `get` gives the first value, `get_all` every value. `add_bin` and `get_bin` carry a `-bin` entry as unpadded base64. *(ADR 1286)*

**std.net.63** — `frame(body)` prefixes a message with a flag byte 0 and its length as 4 bytes big-endian. A `Decoder` joins chunks into messages: `feed(chunk)`, then `next()` gives a whole message or none. Details: [below](#more-on-stdnet63). *(ADR 1286)*

**std.net.64** — `format_timeout(ms)` writes a `grpc-timeout` value of at most 8 digits (`1500m`; a longer time uses `S`, `M` or `H`); `parse_timeout(v)` reads units `H M S m u n` into milliseconds, rounding up, and is none for anything else. Details: [below](#more-on-stdnet64). *(ADR 1286)*

**std.net.65** — `request_headers(path, authority, tls, timeout_ms, md)` is the request header list (`:method POST`, `:scheme`, `:path`, `:authority`, `content-type: application/grpc`, `te: trailers`, `grpc-timeout` when `timeout_ms > 0`, then the metadata). `response_headers(md)` and `trailers(status, md)` are the server's; `status_from(h)` reads `grpc-status` and `grpc-message` from a trailer block, and is `Unknown` when `grpc-status` is missing. `code_from_http(status)` maps the HTTP status of a response that is not gRPC. *(ADR 1286)*

```ail rules=std.net.60,std.net.61,std.net.62,std.net.63,std.net.64,std.net.65
use std.net.grpc

fn main() !
    mut d := grpc.decoder()
    d.feed(grpc.frame(b"hello") + grpc.frame(b"x"))
    first := d.next()?
    print((first else b"").text())                      # hello
    print(grpc.format_timeout(1500))                    # 1500m
    st := grpc.status_from(grpc.trailers(grpc.Status(code: grpc.Code.NotFound, message: "no 100%"), grpc.metadata()))
    print("{st.code.name()} {st.message}")              # NOT_FOUND no 100%
```

**std.net.66** — `server()` is a gRPC server; `s.handle(path, handler)` answers calls to `/pkg.Service/Method` with `handler fn(Call) ! GrpcError`; a handler fails a call with `status_error(code, message)`, the `GrpcError` of that status. One handler shape covers unary and the three streaming kinds. Details: [below](#more-on-stdnet66). *(ADR 1286)*

**std.net.67** — A `Call` has `path`, `peer`, `metadata` (custom entries only: no pseudo-header fields, `content-type`, `te` or `grpc-*`) and `timeout_ms` (the `grpc-timeout`, 0 when none; the server does not cancel a handler at the deadline). Details: [below](#more-on-stdnet67). *(ADR 1286)*

**std.net.68** — The call ends with a trailer block of `grpc-status`, `grpc-message` (escaped, `std.net.64`) and the entries of `set_trailer`, also when it failed before any message (the headers are sent first, so a status always comes in the trailers). Details: [below](#more-on-stdnet68). *(ADR 1286)*

**std.net.69** — `s.run(l net.Listener) ! Trapped` serves every connection `l` accepts, each on a task of its own, until `l.close()` (connections still open are served until they end); `s.serve(addr)` listens first. Details: [below](#more-on-stdnet69). *(ADR 1286)*

**std.net.70** — `connect(addr str) Client ! GrpcError` opens `HOST:PORT` over h2c (HTTP/2 with prior knowledge, no TLS yet: the TLS client has no way to offer `h2` on a `Conn`) and sends the preface and SETTINGS. `ch.close()` closes it. Details: [below](#more-on-stdnet70). *(ADR 1286)*

**std.net.71** — `ch.start(path, opts) ! GrpcError` sends the request headers (`std.net.65`); `opts` is `call_options()` with `timeout_ms` (0: none) and `metadata`. `ch.send(msg)` sends a message, `ch.close_send()` ends the request, `ch.recv() bytes? ! GrpcError` gives the next response message and none when the call ended with `Ok`; a call that ends with another status fails with it (from the trailers, or from the headers of a trailers-only answer; a response with HTTP status other than 200 and no `grpc-status` maps as `code_from_http`; a reset stream is `Cancelled` for CANCEL and `Unavailable` otherwise). `ch.header(name)` and `ch.trailer(name)` read response metadata, `ch.cancel()` sends RST_STREAM CANCEL. *(ADR 1286)*

**std.net.72** — `ch.unary(path, req, opts) bytes ! GrpcError` is `start`, `send`, `close_send` and one `recv`; no message or more than one fails with `Internal`. Details: [below](#more-on-stdnet72). *(ADR 1286)*

```ail norun rules=std.net.66,std.net.67,std.net.68,std.net.69,std.net.70,std.net.71,std.net.72
use std.net.grpc

fn hello(call grpc.Call) ! grpc.GrpcError
    name := call.recv()? else b"world"
    call.send(b"hello " + name)?

fn main() !
    mut s := grpc.server()
    s.handle("/greet.Greeter/SayHello", hello)
    s.serve("127.0.0.1:50051")?
```

The tests are `tests/native/run/net_grpc.ail` (the protocol layer) and `tests/native/run/net_grpc_server.ail` (calls over raw HTTP/2 frames) and `tests/native/run/net_grpc_client.ail` (the client against the server); `tools/grpc-interop/run.sh` checks the server against Python grpcio (unary, all streaming kinds, errors, a 1 MB message).


**std.net.73** — `udp(addr str) Udp ! NetError` opens a UDP socket bound to `addr`, `HOST:PORT` as for `listen` (`std.net.12`): port 0 takes a free port, host `0.0.0.0` every interface. `u.addr() str` is the bound `ip:port`. `u.close()` closes the socket; after it every call fails with kind `Closed`. Like the rest of `std.net` it is IPv4 only, and one task at a time receives on a `Udp` (a second one waits for each datagram to be taken out whole); any task may send on it, also while another receives, and each datagram goes out whole (ADR 1239 amendment). It is closed once, when no task uses it. The effects are `net` and `io` (`std.net.1`): a socket is a client until it sends. Under `--allow` (`eff.allow.4`) binding a port other than 0 needs `net.serve` for that port, since other programs send to it. *(ADR 1239)*

**std.net.74** — `u.send_to(addr str, data bytes) ! NetError` sends `data` as one datagram to `HOST:PORT`, the host resolved as for `connect`. A datagram holds at most 65507 bytes (more fails with kind `Other`) and may be empty. Sending does not mean arriving: a datagram can be lost, repeated or reordered, and a send to a port where nothing listens still succeeds. A name that has no address fails with kind `NotFound`, a malformed address with `BadUrl`. Under `--allow` the destination needs `net` for its host and port. *(ADR 1239)*

**std.net.75** — `u.recv(timeout_ms int) Datagram? ! NetError` waits for the next datagram and returns `struct Datagram { data bytes, from str }`: its bytes, and the sender's `ip:port`, so a reply is `u.send_to(d.from, ...)`. It is absent when none arrived within `timeout_ms` milliseconds; `0` takes only one already waiting, and a negative timeout waits without a limit. Datagrams keep their boundaries: each `recv` returns exactly one. *(ADR 1239)*

**std.net.76** — `lookup(host str) List[str] ! NetError` gives every IPv4 address of `host` as `a.b.c.d` text, in the resolver's order and without repeats. An address gives itself, `localhost` gives `127.0.0.1`, and a name in the hosts file the address there. Any other name goes to the system resolver (`getaddrinfo`) on macOS, and on Linux and Windows to the `A` records (RFC 1035) from the first of up to three DNS servers that knows the name, those of `/etc/resolv.conf` on Linux and of the system's settings on Windows. A name with no address, or an empty one, fails with kind `NotFound`. `send_to` uses the first address; `connect`, `connect_tls` and `get` try them all (std.net.88). It gives IPv4 addresses only, so a program written before IPv6 sees what it saw; `lookup_v6` and `lookup_all` (std.net.85) give the others. *(ADR 1239, ADR 1376)*

```ail rules=std.net.73,std.net.74,std.net.75,std.net.76
use std.net

fn main() !
    a := net.udp("127.0.0.1:0")?
    b := net.udp("127.0.0.1:0")?
    a.send_to(b.addr(), b"ping")?
    d := b.recv(2000)? else return
    print(d.data.text())                       # ping
    b.send_to(d.from, b"pong")?
    if r := a.recv(2000)?
        print(r.data.text())                   # pong
    if late := b.recv(10)?
        print("more from {late.from}")
    else
        print("nothing more")                  # nothing more
    print(net.lookup("localhost")?.join(","))  # 127.0.0.1
    a.close()
    b.close()
```

**std.net.77** — `connect_within(host str, port int, ms int) Conn ! NetError` and `connect_tls_within(host str, port int, ms int) Conn ! NetError` are `connect` and `connect_tls` (`std.net.12`) whose connect step gives up after `ms` milliseconds with kind `TimedOut`, as `connect_ms` does for the HTTP calls (`std.net.27`); `connect_tls_within` also gives each read of the TLS handshake `ms` milliseconds. The connection that results has the default timeout of 30000 ms (`c.set_timeout`). `websocket.connect_within(url str, ms int) WebSocket ! WsError` is `websocket.connect` (`std.net.33`) the same way, and fails with kind `TimedOut`. `ms` is not checked: 0 or less fails at once with `TimedOut` unless the connect completes immediately. *(ADR 1372)*

```ail norun rules=std.net.77
use std.net

fn main() !
    c := net.connect_within("example.com", 80, 3000) else err
        print("gave up: {err.kind}")      # TimedOut when the host drops the packets
        return
    c.close()
```

**std.net.109** — `connect_unix(path str) Conn ! NetError` and `connect_unix_within(path str, ms int) Conn ! NetError` connect to the Unix-domain stream socket at `path` (Linux, macOS, Windows 10 and later), giving up after `ms` or the default connect time. The `Conn` is the TCP one: reads, writes, `set_timeout` and `close` behave as std.net.12 says. Its `peer()` is `unix:PATH`; A path that is empty, holds a NUL byte, or is longer than the system's limit (107 bytes, 103 on macOS) fails with kind `bad_url`; no socket at the path is `not_found`, a socket nobody listens on `refused`. The call needs write access to `path` under the program's `fs` policy and has the `net`, `io` and `fs` effects. *(ADR 1508)*

**std.net.110** — `listen_unix(path str) Listener ! NetError` creates a Unix-domain stream socket file at `path` and listens on it; `accept` gives `Conn`s as a TCP listener does, and `l.addr()` is `unix:PATH`. An accepted connection's `peer()` is `unix:` (the client has no name). The socket file stays after `close`; a later `listen_unix` replaces a socket file that nobody listens on, but never another kind of file or a live socket (kind `bind`). File permissions follow the umask. Path rules, policy and effects are those of std.net.109. *(ADR 1508)*

```ail rules=std.net.109,std.net.110
use std.fs
use std.net
use std.proc

fn serve(l net.Listener) !
    c := l.accept()?
    c.write("hi {c.read_line()?}\n")?
    c.close()

fn main() !
    dir := "ail-unix-{proc.pid()}"                              # short: macOS allows 103 bytes
    fs.make_dir(dir)?
    path := "{dir}/app.sock"
    l := net.listen_unix(path)?
    t := spawn serve(l)
    c := net.connect_unix(path)?
    c.write("there\n")?
    print(c.read_line()?)                                       # hi there
    print(c.peer() == l.addr())                                 # true
    c.close()
    t.wait()?
    l.close()
    fs.remove(path)?
    fs.remove(dir)?
```

**std.net.78** — `stats() Map[str, int]` gives the counters of the process's network use since it started, for tests and network panels: `connections_opened` (connections the process dialled, TCP only, any protocol), `connections_reused` (HTTP requests served by a connection from the pool, `std.net.19`), `tls_full_handshakes` and `tls_resumed_handshakes` (client handshakes, `std.tls.5`), `http1_requests` (HTTP/1.1 requests written, a request sent again counts again), `h2_streams` (HTTP/2 streams that ended with a response, `std.net.31`), and `bytes_in` and `bytes_out` (bytes the process's sockets received and sent, TLS records included). Every key is always present. The counters are shared by all tasks and only grow; the call has no effects (`std.net.1`) and is not recorded: under replay it reports the replaying process's own counters. *(ADR 1372)*

```ail norun rules=std.net.78
use std.net

fn main() !
    before := net.stats()
    net.get("http://example.com/")?
    after := net.stats()
    print(after["bytes_in"] - before["bytes_in"] > 0)    # true
    print(after["http1_requests"] - before["http1_requests"])  # 1
```

**std.net.111** — `relay(a Conn, b Conn, idle_ms int) (int, int) ! NetError` copies bytes both ways between two connections, plain or TLS, from the calling task, and returns how many went from `a` to `b` and from `b` to `a`. Bytes already read into either connection's buffer go first. It ends when either side ends its stream (a close, a TLS close_notify, a reset or a broken pipe) or when neither sends for `idle_ms`; it does not close either connection. A write that makes no progress for the receiving connection's timeout, or a TLS failure, fails with that connection's kind. `idle_ms` below 1, or `a` and `b` the same connection, fails with kind `other`. While it runs no other task may use `a` or `b`. *(ADR 1509)*

```ail norun rules=std.net.111
use std.net

fn tunnel(client net.Conn) !
    backend := net.connect("127.0.0.1", 9000)?
    up, down := net.relay(client, backend, 60000)?
    print("{up} bytes up, {down} down")
    client.close()
    backend.close()

fn main() !
    l := net.listen("127.0.0.1:8080")?
    tunnel(l.accept()?)?
```

**std.net.119** — `wait_readable(conns List[Conn], ms int) int ! NetError` waits until one of `conns` has something to read and returns its index; when several have, the lowest. A connection is ready when it holds bytes already read into its buffer or decrypted TLS plaintext, when its socket has bytes, or when it has reached its end or failed (a read then says which). It returns -1 when none is ready after `ms` milliseconds; 0 or less polls once without waiting. It reads nothing, so a TLS connection that is ready may still wait in `read_bytes` for the rest of a record. An empty list or more than 1024 connections fails with kind `other`, a closed connection with kind `closed`. With it one task serves several connections, each still used from that task alone (std.net.41). *(ADR 1550)*

```ail norun rules=std.net.119
use std.net

fn main() !
    l := net.listen("127.0.0.1:8080")?
    a := l.accept()?
    b := l.accept()?
    while true
        i := net.wait_readable([a, b], 30000)?
        if i < 0
            break
        c := if i == 0 then a else b
        got := c.read_bytes(4096)?
        if got.len() == 0
            break
        print("{i}: {got.len()} bytes")
```

**std.net.79** — A signature that a certificate's issuer made is checked once per process: the TLS client keeps the pairs (certificate, issuer certificate) whose signature verified, as SHA-256 digests of their DER bytes, up to 256 pairs, oldest replaced first, behind a lock. The result depends on those two certificates alone, so a later handshake that sends the same chain skips the signature checks of the chain and still checks everything else (dates, names, usage, constraints, trust) and the server's own CertificateVerify signature. *(ADR 1372)*

```ail norun rules=std.net.79
use std.net

fn main() !
    net.get("https://example.com/")?
    # A later handshake that gets the same chain skips the chain's signature checks.
    net.get("https://example.com/")?
    print("ok")
```

**std.net.112** — `tls_options() TlsOptions` gives the TLS client settings of `connect_tls`: `roots str` (PEM certificates to trust instead of the system's roots; `""` for the system's), `verify bool` (`true`), `server_name str` (the name sent as SNI and checked against the certificate; `""` for the host dialled), `client TlsCert?` (a certificate chain and key to present when the server asks; `none`), and `alpn List[str]` (protocols to offer, in order; empty for none). `verify = false` skips the chain and name checks but still requires the server to prove it holds its certificate's key; it is for tests and closed networks. *(ADR 1510)*

**std.net.113** — `connect_tls_with(host str, port int, ms int, opts TlsOptions) Conn ! NetError` is `connect_tls_within` (std.net.77) with `opts`. It fails with kind `bad_request` before dialling when `roots` holds no PEM certificate, `server_name` is not a host name, or an ALPN name is empty, over 255 bytes, or the names total over 200 bytes; with kind `tls` when `client` does not parse; when the server asks for a certificate, `client` is sent with a CertificateVerify in a scheme the request lists (ECDSA P-256, or RSA-PSS for an RSA key); without one, or with no scheme in common, the client answers with no certificate. `c.alpn()` names the protocol the server chose from `alpn`, or `""`. Session tickets are cached per host and options (with or without `alpn`), so a session is never resumed under different trust settings: one made with `verify = false` or other `roots` is offered only by a connection with the same settings. `HTTPS_PROXY` applies as for `connect_tls`. *(ADR 1510)*

```ail norun rules=std.net.112,std.net.113
use std.fs
use std.net

fn main() !
    mut o := net.tls_options()
    o.roots = fs.read_text("internal-ca.pem")?
    o.server_name = "app.internal"
    o.client = net.TlsCert(cert: fs.read_text("proxy.pem")?, key: fs.read_text("proxy.key")?)
    o.alpn = ["h2", "http/1.1"]
    c := net.connect_tls_with("10.0.0.7", 8443, 3000, o)?
    print(c.alpn())                                             # h2
    c.close()
```

**std.net.85** — `lookup_v6(host str) List[str] ! NetError` gives every IPv6 address of `host`, and `lookup_all(host str) List[str] ! NetError` every address of both families with the IPv6 ones first, each family in the resolver's order and without repeats; both fail with kind `NotFound` for a name with none of the family asked for. `lookup` keeps giving IPv4 addresses only. *(ADR 1376)*

**std.net.86** — an IPv6 address is written as RFC 4291 section 2.2 has it: up to eight groups of one to four hex digits, one `::` for a run of zero groups, and the last 32 bits as `a.b.c.d` if wanted; no zone (`%eth0`). Its text from `lookup_v6`, `lookup_all`, `Conn.peer` and `Listener.addr` is the form of RFC 5952: lower case, no leading zeros, the longest run of two or more zero groups (the first of equals) as `::`, and `::ffff:a.b.c.d` for an IPv4-mapped address. A literal is not looked up: it gives itself, so `lookup_all("[::1]")` is `["::1"]` and `lookup("::1")` fails with `NotFound`. A name with a colon that is not a literal is `NotFound`. *(ADR 1376)*

**std.net.87** — an IPv6 host is written in brackets wherever a port follows it: `net.listen("[::1]:8080")`, `net.udp` excepted (std.net.73 stays IPv4), `http://[::1]:8080/`, `ws://[::1]/`, `net.connect("::1", 8080)` (here the host is its own argument and the brackets are optional). `[::]` listens on every IPv6 address and takes IPv4 connections too; a listener on a name keeps its IPv4 address. A `HOST:PORT` whose host has a colon and no brackets is a `BadUrl`. A `Host` header and the TLS certificate check keep the bracketed form (an IP address entry of the certificate is matched, std.tls.2). `Conn.peer` and `Listener.addr` read `[v6]:port` for an IPv6 address. *(ADR 1376)*

**std.net.88** — `connect`, `connect_tls`, `get` and every other call that opens a connection to a name try its addresses as RFC 8305 (Happy Eyeballs) says: IPv6 first, then the families alternate; the first attempt starts at once, the next 250 ms later, or at once when an attempt fails; the first to connect wins and the others close. The time limit (`connect_within`, std.net.77) covers the whole race; one address is a plain connect. A host without IPv6 support skips the IPv6 addresses without waiting. When every attempt fails, the error is that of the last. *(ADR 1376)*

**std.net.89** — name resolution gives both families: `localhost` is `::1` and `127.0.0.1`; the hosts file gives every address of a name; macOS asks `getaddrinfo`; Linux and Windows ask the first of up to three IPv4 DNS servers that knows the name for its `AAAA` records and then its `A` records (RFC 3596). An answer with no record of the type asked for ends that query at once. DNS servers with an IPv6 address are not used. *(ADR 1376)*

```ail rules=std.net.85,std.net.86,std.net.87,std.net.88,std.net.89
use std.net

fn main() !
    print(net.lookup_all("[2001:DB8:0:0:0:0:0:1]")?.join(","))  # 2001:db8::1
    print(net.lookup_all("::ffff:1.2.3.4")?.join(","))          # ::ffff:1.2.3.4
    print(net.lookup_v6("localhost")?.join(","))                # ::1
    print(net.lookup_all("localhost")?.join(","))               # ::1,127.0.0.1
    print(net.lookup("localhost")?.join(","))                   # 127.0.0.1
    l := net.listen("127.0.0.1:0")?
    port := l.addr().split(":")[1].to_int() else 0
    c := net.connect("localhost", port)?                        # ::1 first, then 127.0.0.1
    print(c.peer().starts_with("127.0.0.1:"))                   # true
    c.close()
    l.close()
```

**std.net.108** — `c.local() str` is the address of this end of a connection, as the system has it (`getsockname`), in the text `c.peer()` uses: `ip:port`, or `[v6]:port` for IPv6 (std.net.86). A connection accepted on a listener bound to `0.0.0.0` or `[::]` gives the address the client actually reached; it works the same for plain and TLS connections, and is `""` once the connection is closed. *(ADR 1506)*

```ail rules=std.net.108
use std.net

fn main() !
    l := net.listen("127.0.0.1:0")?
    port := l.addr().split(":")[1].to_int() else 0
    c := net.connect("127.0.0.1", port)?
    s := l.accept()?
    print(s.local() == l.addr())                                # true
    print(c.local() == s.peer())                                # true
    c.close()
    print(c.local())                                            # (empty)
    s.close()
    l.close()
```

**std.tls.1** — TLS handshake and record failures: A record that is too long, a Finished message that does not verify, or any other handshake or record error fails with kind `tls` as a `TlsError` of kind `Protocol`, and its message names the defect. *(ADR 0360)*

**std.tls.2** — certificate check failures: A certificate that is malformed, has a bad time, a trailing byte, a non-minimal length or an unexpected element, or that does not match the server, fails with kind `tls` as a `TlsError` of kind `Certificate`. So does a chain whose path to a trusted root is more than eight certificates deep or takes more than 100 signature checks to find, and a signature under an RSA key whose public exponent is longer than 5 bytes, so a peer's certificates cost a bounded amount of work. A CA's excluded DNS subtree also rejects a wildcard name that can stand for a name in it (`*.example.com` under a constraint excluding `www.example.com`). *(ADR 0360)*

**std.tls.3** — protocol and root-store failures: A protocol error that is not a record error, and a root-store error passed through, fail with kind `tls` as a `TlsError` of kind `Protocol`. A server name of more than 255 bytes is such an error, raised before anything is sent. *(ADR 0360)*

**std.tls.4** — crypto primitive failures: a primitive's failure surfaces only as a TLS failure of kind `tls`, never as a separate error of its own. *(ADR 0360)*

**std.tls.5** — session resumption: the TLS client keeps the session tickets (RFC 8446 section 4.6.1) a server sends and offers the newest unexpired one for the same host, peer address and ALPN choice on its next handshake (`psk_dhe_ke`, a binder over the hello). A server that accepts it skips the certificate exchange; one that ignores it or sends no tickets gets a full handshake, with the same checks as before. A ticket is used once, kept for at most the server's lifetime or 7 days, 2 per origin and 16 in all, and is dropped when a HelloRetryRequest follows. The cache is shared by every task, behind a lock. With `AIL_NET_DEBUG` set a line `tls: HOST resumed handshake` or `full handshake` names the outcome. 0-RTT early data is never sent. *(ADR 1339)*

```ail norun rules=std.tls.5
use std.net

fn main() !
    mut o := net.options()
    o.headers["Connection"] = "close"
    for _ in 0..2
        r := net.request("GET", "https://example.com/", o)?
        print(r.status)          # the second handshake resumes the first one's ticket
```

```ail norun rules=std.net.27
use std.net

fn kind_of(url str) str
    r := net.get(url) else err
        return "{err.kind}"
    return "ok"

fn main()
    print(kind_of("https://no-such-host.invalid"))
```

```ail norun rules=std.net.28
use std.net

fn kind_of(url str) str
    r := net.get(url) else err
        return "{err.kind}"
    return "ok"

fn main()
    print(kind_of("https://no-such-host.invalid"))
```

```ail norun rules=std.tls.1
use std.net

fn kind_of(url str) str
    r := net.get(url) else err
        return "{err.kind}"
    return "ok"

fn main()
    print(kind_of("https://no-such-host.invalid"))
```

```ail norun rules=std.tls.2
use std.net

fn kind_of(url str) str
    r := net.get(url) else err
        return "{err.kind}"
    return "ok"

fn main()
    print(kind_of("https://no-such-host.invalid"))
```

```ail norun rules=std.tls.3
use std.net

fn kind_of(url str) str
    r := net.get(url) else err
        return "{err.kind}"
    return "ok"

fn main()
    print(kind_of("https://no-such-host.invalid"))
```

```ail norun rules=std.tls.4
use std.net

fn kind_of(url str) str
    r := net.get(url) else err
        return "{err.kind}"
    return "ok"

fn main()
    print(kind_of("https://no-such-host.invalid"))
```

```ail rules=std.net.26
use std.net
use std.compress

fn once(srv net.Server) !
    ex := srv.accept()?
    ex.respond_bytes(200, {"content-encoding": "gzip"}, compress.gzip("zipped".to_bytes()))?

fn main() !
    srv := net.serve("127.0.0.1:0")?
    t := spawn once(srv)
    print(net.get("http://{srv.addr()}/")?.body)
    t.wait()?
```

```ail rules=std.net.23,std.net.24,std.net.25
use std.net
use std.net.http
use std.net.jar

fn hi(r net.Request) net.Response
    net.Response(status: 200, headers: {}, body: "hi")

fn main() !
    mut j := jar.new()
    j.set_cookie("https://shop.test/", "l=1; SameSite=Lax")
    j.set_cookie("https://shop.test/", "s=2; SameSite=Strict")
    print(j.header_from("https://shop.test/", "https://other.test/", true))
    print(j.header_from("https://shop.test/", "https://other.test/", false) == "")
    srv := net.serve("127.0.0.1:0")?
    t := spawn http.run(srv, hi)
    print(net.get("http://{srv.addr()}/")?.body)
    b := net.open("GET", "http://{srv.addr()}/", net.options())?
    print(b.read_bytes(100)?.len())
    b.close()
    srv.shutdown()
    t.wait()?
```

```ail rules=std.net.19,std.net.20,std.net.21,std.net.22
use std.net
use std.net.http
use std.net.jar

fn site(r net.Request) net.Response
    if r.path == "/login"
        return net.Response(status: 302, headers: {"location": "/home"}, body: "", all_headers: {"set-cookie": ["sid=abc; Path=/"]})
    net.Response(status: 200, headers: {}, body: "{r.peer} {r.headers.get("cookie") else "-"}")

fn main() !
    srv := net.serve("127.0.0.1:0")?
    t := spawn http.run(srv, site)
    base := "http://{srv.addr()}"
    mut j := jar.new()
    a := j.get("{base}/login")?.body.split(" ")
    b := j.get("{base}/again")?.body.split(" ")
    print("{a[1]} {a[0] == b[0]}")
    mut o := net.options()
    o.total_ms = 5000
    o.headers["Transfer-Encoding"] = "chunked"
    o.body = "data"
    print(net.request("POST", "{base}/x", o)?.status)
    srv.close()
    t.wait()?
```

```ail rules=std.net.17,std.net.18
use std.net
use std.net.http

fn page(r net.Request) net.Response
    cookies := {"set-cookie": ["a=1; Expires=Wed, 21 Oct 2026 07:28:00 GMT", "b=2"]}
    net.Response(status: 200, headers: {}, body: "hi {r.path}", all_headers: cookies)

fn main() !
    srv := net.serve("127.0.0.1:0")?
    t := spawn http.run(srv, page)
    r := net.get("http://{srv.addr()}/x")?
    print("{r.body} {r.all_headers["set-cookie"].len()} {r.headers["set-cookie"]}")
    srv.close()
    t.wait()?
```

```ail
use std.net

fn answer(srv net.Server) !
    ex := srv.accept()?
    q := ex.request.query.get("name") else "world"
    ex.respond(net.Response(status: 200, headers: {}, body: "hello {q}"))?

fn main() !
    srv := net.serve("127.0.0.1:0")?
    t := spawn answer(srv)
    r := net.get("http://{srv.addr()}/?name=ail")?
    print(r.body)
    t.wait()?
```

```ail rules=std.net.16
use std.net

fn echo(srv net.Server) !
    ex := srv.accept()?
    ex.respond_bytes(200, {}, ex.request.data + b"!")?

fn main() !
    srv := net.serve("127.0.0.1:0")?
    t := spawn echo(srv)
    r := net.post_bytes("http://{srv.addr()}/", b"\x01\x02", "application/octet-stream")?
    print("{r.status} {r.data.hex()}")
    t.wait()?
```

## Clock: `std.time`

**std.time.1** — `now_ms() int` returns the time in milliseconds since
1970-01-01T00:00:00Z. *(ADR 0157)*

```ail rules=std.time.1
use std.time

fn main()
    print(time.now_ms() > 0)
```

**std.time.2** — `sleep_ms(ms int)` pauses the program for at least `ms`
milliseconds. A negative `ms` traps. *(ADR 0157)*

```ail rules=std.time.2
use std.time

fn main()
    time.sleep_ms(1)
    print("woke")
```

**std.time.3** — `mono_ns() int` is a monotonic clock in nanoseconds: it never
goes back when the wall clock is set, so it measures elapsed time and sets
deadlines. Its zero is not defined (not the epoch), so only differences of two
readings mean anything. It reads `CLOCK_MONOTONIC` on Linux,
`clock_gettime_nsec_np(CLOCK_UPTIME_RAW)` on macOS (it stops while the machine
sleeps) and the performance counter on Windows. It needs the `clock`
capability, like `now_ms`. In a test after `test.clock(ms)` it is `ms` in
nanoseconds (test.stub.4). *(ADR 1221)*

**std.time.4** — `since_ms(start_ns int) int` is the whole milliseconds from
the reading `start_ns` of `mono_ns()` to now, truncated toward zero. *(ADR 1221)*

```ail rules=std.time.3,std.time.4
use std.time

fn main()
    start := time.mono_ns()
    time.sleep_ms(5)
    print(time.mono_ns() >= start + 5_000_000)   # true
    print(time.since_ms(start) >= 5)             # true
```

**std.time.5** — `cpu_ms() int` is the processor time the process has used, user plus
system, over all its threads, in whole milliseconds. It only grows, and a program that
waits (a sleep, a blocked read) adds nothing to it, so the difference of two readings
over a stretch of work, set against `since_ms` over the same stretch, says how much of
the time the process was running. It reads `getrusage(RUSAGE_SELF)` on Linux and macOS
and `GetProcessTimes` on Windows. It needs the `clock` capability. It is not stubbed by
`test.clock`; under record and replay it is a recorded value.

```ail rules=std.time.5
use std.time

fn main()
    start := time.cpu_ms()
    mut x := 0
    for i in 0..50_000_000
        x += i % 7
    print(x > 0)                          # true
    print(time.cpu_ms() >= start)         # true
    wall := time.mono_ns()
    time.sleep_ms(50)
    print(time.since_ms(wall) >= 50)      # true
```

**std.time.6** — *(experimental)* `voluntary_switches() int?` and `involuntary_switches() int?` are the number of
times the process's threads gave up the processor by waiting (a sleep, a blocked read, a lock) and the number of times the
system took it away (the time slice ran out, or a thread of higher priority woke). Both only grow. A program that sleeps
or waits a lot shows many voluntary switches; one that competes for cores shows involuntary ones. They read
`ru_nvcsw` and `ru_nivcsw` of `getrusage(RUSAGE_SELF)` on Linux and macOS and are `none` on Windows, which keeps no such count. They need the `clock`
capability, are not stubbed by `test.clock`, and under record and replay are recorded values. *(ADR 1429)*

```ail rules=std.time.6
use std.time

fn main()
    before := time.voluntary_switches() else return
    time.sleep_ms(10)
    time.sleep_ms(10)
    after := time.voluntary_switches() else return
    print(after - before >= 2)            # true
    involuntary := time.involuntary_switches() else 0
    print(involuntary >= 0)               # true
```

## Calendar: `std.time.date`

A standard module written in AIL (`use std.time.date`, ADR 0447). A
**duration** is an `int` of milliseconds (`duration_text` writes one, `parse_duration` reads one); the constants `date.SEC`, `MIN`,
`HOUR` and `DAY` name the usual ones. A **zone** is a `str`: `"UTC"` (or
`"Z"`), a fixed offset such as `"+05:30"` (`±HH`, `±HHMM` or `±HH:MM`), or an
IANA name such as `"America/New_York"` read from the platform's tz database
(`std.tz`, ADR 0448).

**std.date.1** — `Date(year, month, day)` is a day of the proleptic Gregorian
calendar. `Date.new(y, m, d)` is `none` unless the day exists.
`is_leap(y)` and `days_in_month(y, m)` follow the Gregorian rules. A `Date`
compares by year, then month, then day, and prints as its `iso()` text.

**std.date.2** — `d.days()` is the number of days since 1970-01-01, negative
before it; `Date.from_days(n)` is its inverse.

**std.date.3** — `d.weekday()` is 1 for Monday to 7 for Sunday; `d.yday()`
is 1 for January 1.

**std.date.4** — `d.add_days(n)` and `a.since(b)` (days from `b` to `a`) are
exact for any `n`.

**std.date.5** — `d.add_months(n)` moves the month and keeps the day, except
that a day the target month lacks becomes that month's last day (January 31
plus one month is February 28 or 29). `d.add_years(n)` is `add_months(12 * n)`,
so February 29 becomes February 28 in a common year. *(ADR 0449)*

**std.date.6** — `DateTime` is an instant seen in a zone: `date`, `hour`,
`minute`, `second`, `ms`, `offset` (seconds east of UTC at that instant) and
`zone`. `==` compares these fields, so the same instant in two zones is not
equal; `a.unix_ms() == b.unix_ms()` and `a.before(b)` compare instants.

**std.date.7** — `date.utc(ms)` and `date.at(ms, zone)` give the instant `ms`
milliseconds after 1970-01-01T00:00:00Z; `at` fails with `DateError` for an
unknown zone. `dt.in_zone(zone)` is the same instant in another zone. Reading
a local time in a zone (`parse_in`, `add_days`, `add_months`, `add_years`)
resolves it to an instant: a local time that happens twice (the clock goes
back) takes the first, and one that is skipped (the clock goes forward) takes
the offset in force before the change, so it lands just after the gap.
*(ADR 0449)*

**std.date.8** — `dt.unix_ms()`, `a.before(b)` and `a.since(b)` (milliseconds
from `b` to `a`) work on instants.

**std.date.9** — `dt.iso()` is `YYYY-MM-DDTHH:MM:SS`, then `.mmm` unless the
milliseconds are zero, then `Z` for offset 0 or `±HH:MM`. `d.iso()` is
`YYYY-MM-DD`. Years below 1000 are padded to four digits. *(ADR 0450)*

**std.date.10** — `dt.format(pattern)` replaces these tokens and copies the
rest: `%Y` year, `%y` two-digit year, `%m` month, `%d` day, `%e` day padded
with a space, `%j` day of year, `%H` hour, `%I` 12-hour, `%p` AM or PM, `%M`
minute, `%S` second, `%f` milliseconds, `%a` and `%A` weekday name, `%b` and
`%B` month name (English), `%z` `+0530`, `%:z` `+05:30`, `%Z` the zone text,
`%s` Unix seconds, `%%` a percent sign. An unknown token such as `%q` is kept
as written. *(ADR 0451, extended by std.date.23)*

**std.date.11** — `date.now()` is the current instant in UTC and
`date.now_local()` the current instant in the system zone (`tz.system()`, UTC
when that zone isn't installed). Both read the clock, so `--deterministic`
rejects a program that reaches them (`eff.det.1`); the rest of the module is
pure.

**std.date.12** — `dt.add_ms(n)` adds elapsed time. `dt.add_days(n)`,
`add_months(n)` and `add_years(n)` keep the wall-clock time in the same zone
(std.date.7), so across a clock change a day may last 23 or 25 hours.

**std.date.13** — `date.parse_date(text)` reads `YYYY-MM-DD`.

**std.date.14** — `date.parse_iso(text)` reads `YYYY-MM-DD` and `T` (or a
space) and `HH:MM[:SS[.fraction]]` and an offset `Z`, `±HH`, `±HHMM` or
`±HH:MM`; digits of the fraction past milliseconds are dropped. The result is
in the text's own offset. Text with no offset is an error; `date.parse_in(text,
zone)` reads it in `zone` instead (an offset in the text still wins). Seconds
go to 59: leap seconds are not supported. *(ADR 0450)*

**std.date.15** — Refused text, zones and dates fail with `DateError(text,
why)`, which displays as `why: \`text\``.

**std.date.16** — `date.parse_date(text)` and `date.parse_iso(text)` fail
with `DateError` whose `why` is `no such day` when the text has the right shape
but names no day, such as `2026-02-30`. *(ADR 0449)*

```ail rules=std.date.16
use std.time.date

fn main()
    d := date.parse_date("2026-02-30") else err
        print("{err}")                       # no such day: `2026-02-30`
        date.Date(year: 2000, month: 1, day: 1)
    print(d.days())
```

**std.date.17** — The shape of the date fails with `DateError` and why
`expected YYYY-MM-DD`, `expected a 4-digit year`, `expected a 2-digit month` or
`expected a 2-digit day`, for `parse_date` and for the date part of `parse_iso`.
*(ADR 0783)*

**std.date.18** — The time part of `parse_iso` fails with why `expected \`T\`
between the date and the time`, `expected a time after the date`, `expected a
2-digit hour`, `expected a 2-digit minute`, `expected HH:MM`, `expected a 2-digit
second`, `expected digits after \`.\``, or `seconds go to 59 (leap seconds
aren't supported)`. *(ADR 0783)*

**std.date.19** — The offset fails with why `no offset (write Z or +HH:MM, or use
parse_in)` when a `parse_iso` text has none, and `expected Z, +HH:MM or -HH:MM
after the time` when it is malformed. *(ADR 0783)*

**std.date.20** — A zone name the zone data doesn't know fails with why `unknown
zone` and the name as the text, for `date.at` and for a `parse_in` zone.
*(ADR 0783)*

```ail rules=std.date.17
use std.time.date

fn date_why(text str) str
    d := date.parse_date(text) else err
        return err.why
    return "ok {d.iso()}"

fn main()
    print(date_why("2026-2-3"))    # expected YYYY-MM-DD
    print(date_why("2026-02-30"))  # no such day
```

```ail rules=std.date.18
use std.time.date

fn iso_why(text str) str
    t := date.parse_iso(text) else err
        return err.why
    return "ok"

fn main()
    print(iso_why("2026-01-02 1:00"))   # expected a time after the date
    print(iso_why("2026-01-02T10:61Z")) # expected HH:MM
```

```ail rules=std.date.19
use std.time.date

fn iso_why(text str) str
    t := date.parse_iso(text) else err
        return err.why
    return "ok"

fn main()
    print(iso_why("2026-01-02T10:00"))    # no offset (write Z or +HH:MM, or use parse_in)
    print(iso_why("2026-01-02T10:00+5"))  # expected Z, +HH:MM or -HH:MM after the time
```

```ail rules=std.date.20
use std.time.date

fn zone_why(zone str) str
    t := date.at(0, zone) else err
        return err.why
    return "ok"

fn main()
    print(zone_why("Mars/Base"))  # unknown zone
```

**std.date.21** — `date.duration_text(ms int) str` writes a duration as days,
hours, minutes, seconds and milliseconds, largest first and separated by a
space, with the zero parts left out: `3723000` is `1h 2m 3s`, `86401500` is `1d
1s 500ms`. Zero is `0s`. A negative duration is the text of its size with a
leading `-`. *(ADR 1221)*

**std.date.22** — `date.parse_duration(text str) int ! DateError` reads
`NUMBER UNIT` pairs, optionally separated by spaces and in any order, and adds
them: units `d`, `h`, `m`, `s` and `ms` (`90s`, `1h30m`, `2d`, `1h 2m 3s`). A
leading `-` makes the sum negative. The result is milliseconds. Text with no
pair, a number with no unit, a unit with no number, a unit that is not one of
the five, or a sum over 10^18 milliseconds fails with `DateError` and a `why`
of `expected a duration such as 1h30m`, `expected a unit after the number`,
`expected a number before the unit`, ``unknown unit `U` (write d, h, m, s or
ms)`` or `duration too large`. `parse_duration(duration_text(n))` is `n`.
*(ADR 1221)*

```ail rules=std.date.21,std.date.22
use std.time.date

fn why(text str) str
    ms := date.parse_duration(text) else err
        return err.why
    return "{ms}"

fn main()
    print(date.duration_text(3723000))  # 1h 2m 3s
    print(why("1h30m"))                 # 5400000
    print(why("5x"))                    # unknown unit `x` (write d, h, m, s or ms)
```
**std.date.23** — `dt.format(pattern)` also replaces `%C` century, `%k` hour and `%l` 12-hour
padded with a space, `%P` am or pm, `%h` (as `%b`), `%u` weekday 1-7 from Monday, `%w` weekday 0-6
from Sunday, `%U` and `%W` week of the year (Sunday or Monday first, 00-53), `%G`, `%g` and `%V`
the ISO 8601 week year, its last two digits and the week (01-53), and these shorthands: `%F`
`%Y-%m-%d`, `%T` and `%X` `%H:%M:%S`, `%R` `%H:%M`, `%D` and `%x` `%m/%d/%y`, `%r` `%I:%M:%S %p`,
`%c` `%a %b %e %H:%M:%S %Y`, `%n` a newline, `%t` a tab. The names and shorthands are those of
the C locale. A `-` after the `%` drops the padding of a number token (`%-d` is `5` for the fifth)
and `_` pads it with spaces (`%_m`); both leave a name token as it is. An unknown token, with or
without a flag, is kept as written. *(ADR 1247)*

**std.date.24** — `dt.rfc2822()` is `Tue, 20 Oct 2026 17:01:52 +0000` in the offset of `dt`, and
`dt.http_date()` is `Tue, 20 Oct 2026 17:01:52 GMT`, the instant in UTC, the form of the HTTP
`Date`, `Last-Modified` and `Expires` headers (RFC 9110). RFC 3339 text is `dt.iso()`
(std.date.9). *(ADR 1247)*

**std.date.25** — `date.parse_rfc3339(text)` reads an RFC 3339 timestamp: `YYYY-MM-DDTHH:MM:SS`,
an optional fraction and an offset, with `T` or `t` between the date and the time and `Z` or `z`
for UTC. It is stricter than `parse_iso` (std.date.14): seconds and an offset are required and a
space is refused. `date.parse_rfc2822(text)` reads `[Tue,] 20 Oct 2026 17:01[:52] ZONE` as in an
email or HTTP `Date` header, with `±HHMM`, `Z`, `UT`, `UTC`, `GMT` or a North American name
(`EST`, `EDT`, `CST`, `CDT`, `MST`, `MDT`, `PST`, `PDT`) as the zone; the weekday is not checked
and a trailing `(comment)` is dropped. Both fail with `DateError` (std.date.15), the `why` being
that of the failed step. *(ADR 1247)*

**std.date.26** — `date.parse_format(text, pattern)` reads `text` by a pattern in the tokens of
`format` and returns the `DateTime` in the text's own offset; `date.parse_format_in(text,
pattern, zone)` reads text with no offset in `zone` (std.date.14: an offset in the text still
wins). Readable tokens: `%Y` (four digits), `%y` (00-68 is 2000-2068, 69-99 is 1969-1999), `%m`,
`%d`, `%e`, `%j`, `%H`, `%k`, `%I`, `%l`, `%M`, `%S`, `%f` (one to nine digits, kept to
milliseconds), `%p` and `%P` (AM or PM in any case), `%b`, `%B`, `%h`, `%a` and `%A` (a full
name or its first three letters in any case; the weekday is not checked), `%z` (`Z`, `UT`,
`UTC`, `GMT`, `±HH:MM`, `±HHMM`), `%s` (Unix seconds, giving UTC), the shorthands `%F`, `%T`, `%R`,
`%D` and `%r`, `%n` and `%t` (whitespace) and `%%`. A number token takes one or two digits
(three for `%j`), so `%Y%m%d` reads `20261020`. A space in the pattern matches any run of
spaces and tabs, including none; every other pattern character must match. The date must come
from `%Y` with `%m` and `%d` (or `%j`); hour, minute, second and fraction default to 0.
*(ADR 1247)*

**std.date.27** — `parse_format` and `parse_format_in` fail with `DateError` (std.date.15) and
a `why` of `no such day`, `time out of range`, `12-hour clock goes 1 to 12`, `%I needs %p`
(a 12-hour hour with no `%p`), `no offset (use %z, or parse_format_in)`, `the pattern has no
year (add %Y)`, `the pattern has no month and day (add %m and %d, or %j)`, `unexpected text
after the pattern`, `expected \`C\`` for a pattern character `C` the text lacks, `expected a
4-digit year`, `expected a month name`, `expected a weekday name`, `expected AM or PM`,
`expected an offset such as Z, +HH:MM or +HHMM`, `offset out of range`, `unknown zone` or
`can't read the token \`%X\` (std.date.26 lists the ones that can be read)`; a number token with
no digit fails with `expected` and what it reads (`a month`, `a day`, `an hour`...). *(ADR 1247)*

```ail rules=std.date.23,std.date.24,std.date.25,std.date.26,std.date.27
use std.time.date

fn read(text str, pattern str) str
    d := date.parse_format(text, pattern) else err
        return "{err}"
    return d.iso()

fn main()
    t := date.parse_rfc3339("2026-10-20T17:01:52Z") else return
    print(t.format("%F %T, week %V, %-d %B"))  # 2026-10-20 17:01:52, week 43, 20 October
    print(t.rfc2822())                         # Tue, 20 Oct 2026 17:01:52 +0000
    print(t.http_date())                       # Tue, 20 Oct 2026 17:01:52 GMT
    print(read("5/10/2026 9:30 pm +0200", "%d/%m/%Y %I:%M %p %z"))  # 2026-10-05T21:30:00+02:00
    print(read("2026-02-30 Z", "%F %z"))       # no such day: `2026-02-30 Z`
    m := date.parse_rfc2822("Tue, 20 Oct 2026 13:01 EDT") else return
    print(m.http_date())                       # Tue, 20 Oct 2026 17:01:00 GMT
```

## Zones: `std.tz`

**std.tz.1** — `tz.offset(zone, secs)` is the UTC offset in seconds of IANA
zone `zone` at the instant `secs` (seconds since the epoch), or `none` when the
zone isn't installed, the name is empty or unsafe (it may hold only letters,
digits and `/ _ + -`, no `..`, no leading `/`). It reads TZif files (RFC 9636)
from the copy of the IANA database shipped with AIL (`std.tz.3`), so a zone
gives the same offsets on every OS; when that copy is missing it falls back to
`/usr/share/zoneinfo` and the usual alternatives (none on Windows). It applies
the file's POSIX rule for instants after its last transition. It has the
effects `fs` and `env`. *(ADR 0448, ADR 0924)*

```ail rules=std.tz.1
use std.tz

fn main()
    off := tz.offset("Europe/Paris", 0) else 0
    print(off)
```

**std.tz.2** — `tz.system()` is the system zone: `TZ` if it names a safe zone,
else the zone `/etc/localtime` links to (on Windows, the active zone mapped to
its IANA name, `std.tz.3`), else `"UTC"`.

```ail rules=std.tz.2
use std.tz

fn main()
    print(tz.system().len() > 0)
```

**std.tz.3** — AIL ships the IANA tz database as slim TZif files in
`tools/tzdata/zones` under `AIL_ROOT` (the tree `ail` runs from); `tz.offset`
looks there first. When `AIL_ROOT` is unset or the file is missing, a name is
looked up in the system directories, and on Windows it is `none`.
`tz.system()` is `TZ` if it names a safe zone, else the zone `/etc/localtime`
links to, else `"UTC"` (on Windows, `TZ` if it names a safe zone, else the active Windows zone ID mapped to its IANA name by `tools/tzdata/windows-zones.txt`, else `"UTC"`; ADR 0972). UTC and fixed offsets
work everywhere. *(ADR 0924)*

```ail rules=std.tz.3
use std.tz

fn main()
    off := tz.offset("UTC", 0) else 0
    print(off)
```

## Randomness: `std.random`

**std.random.1** — `use std.random` provides `int`, `float`, `seed` and
`shuffle`. Each has the capability `random` (`eff.infer.4`). *(ADR 0206)*

**std.random.2** — `int(lo int, hi int) int` returns a uniformly distributed
integer with `lo <= n <= hi`; both bounds are inclusive. It traps if `lo >
hi`. `float() float` returns a uniformly distributed float with `0 <= x <
1`. *(ADR 0206)*

**std.random.3** — The functions draw from one generator. `seed(s int)`, or
`ail run --seed S`, sets its state from `s`: the draws that follow are then a
function of `s` and of the calls made, so a run repeats. Without a seed the
generator starts from the system's random source, so programs started at the
same moment draw different numbers. Tasks share the generator: no two draws use the same state of it. The sequence for a given seed is not
specified across releases. `--seed` needs an integer (exit status 2
otherwise). *(ADR 0206, ADR 0207, ADR 1906)*

**std.random.4** — `shuffle(mut xs)` reorders any `List[T]` in place so that
every order is equally likely (Fisher-Yates). The argument is marked `mut`
(`own.param.2`) and must be a list. *(ADR 0206)*

**std.random.5** — `ail run --deterministic` rejects every program that
reaches `random` (`eff.det.2`). *(ADR 0207)*

```ail rules=std.random.1,std.random.3,std.random.4
use std.random

fn main()
    random.seed(1)
    mut deck := [1, 2, 3, 4, 5]
    random.shuffle(mut deck)
    print(deck.len())
    print(random.int(1, 6) <= 6)
```

## Streaming files: `std.file`

`use std.file` opens a file as a handle read or written a piece at a time;
`std.fs` reads and writes whole files. Each handle holds one descriptor from its
open to its end (`fd_open`, `fd_read`, `fd_write`, `fd_close`, `std.fs.45` to
`std.fs.48`), so a stream pays one open, not one per part, and acts the same on macOS,
Linux and Windows. Both are `unique` (`own.uniq.1`). A failure is the `fs.IoError` of `std.fs` (`std.err.1`);
misuse by the program (a negative offset or count, `seek` on an appending
writer) traps. *(ADR 1071, ADR 1341)*

**std.file.1** — `open(path str) Reader ! fs.IoError` opens `path` for reading
at byte 0 and fails as `fs.read_range` does (`not_found`, `permission`,
`is_dir`). `r.close()` ends the reader; a reader that goes out of scope ends
too, so a reader cannot leak its descriptor. The reader keeps the file it opened:
renaming, removing or replacing the path meanwhile does not change what it reads
(on Windows the system may refuse such a change while the file is open). A read
after `close` fails with `fs.IoError`. *(ADR 1071, ADR 1341)*

**std.file.2** — `r.read(n int) bytes ! fs.IoError` returns up to `n` bytes
from the position and moves it past them. It returns fewer than `n` only when
the file ends, and empty bytes at the end. A negative `n` traps. A read of
262144 bytes or more is one read of the file, with no copy after it.
*(ADR 1071, ADR 1341)*

**std.file.3** — `r.read_exact(n int) bytes? ! fs.IoError` returns exactly `n`
bytes, or `none` when fewer remain; then the position is unchanged, so a
reader following a growing file may try again. (`io.read_exact`,
`std.io.7`, cannot do that: standard input has no position to restore.)
*(ADR 1071)*

**std.file.4** — `r.read_line() str? ! fs.IoError` returns the next line without
its `\n` or `\r\n` (invalid UTF-8 becomes U+FFFD), or `none` at the end of
the file; a last line with no ending is returned. `r.read_complete_line()`
returns a line only when its `\n` is already in the file and otherwise returns
`none` and leaves the position, so a program following a log that is being
written never sees half a line. A reader at the end of the file sees what is
added later on its next read. *(ADR 1071)*

**std.file.5** — `r.tell() int` is the offset of the next byte; `r.seek(pos
int)` moves it (a negative `pos` traps; a position past the end reads nothing
until the file grows); `r.size() int ! fs.IoError` is the file's size now.
*(ADR 1071)*

```ail norun rules=std.file.1,std.file.2,std.file.3,std.file.4,std.file.5
use std.file

fn main() !
    mut r := file.open("app.log")?
    r.seek(r.size()?)
    while true
        line := r.read_complete_line()? else break
        print(line)
    head := r.read_exact(16)? else b""
    print(head.len())
    r.close()
```

**std.file.6** — `create(path str)`, `append(path str)` and `update(path str)`
each give `Writer ! fs.IoError`. `create` makes the file or empties it and
writes from byte 0; `append` makes it when missing and adds at the end, each
flush being one append, so several writers may add to one file; `update`
makes it when missing, empties nothing and writes from byte 0 so that `seek`
can patch it. They fail as `fs.write_bytes` does. The file stays open from the
call until `close` or `drop`. *(ADR 1071, ADR 1341)*

**std.file.7** — `w.write(text str)`, `w.write_line(text str)` (adds `\n`) and
`w.write_bytes(data bytes)`, each `! fs.IoError`, add to a buffer. At 65536
bytes held the buffer is written, and `w.flush() ! fs.IoError` writes it at
once; after a failed flush the bytes stay buffered. A `write_bytes` of 65536
bytes or more writes what is held, then its own bytes, with no copy. A reader
of the file sees only what has been flushed. *(ADR 1071)*

**std.file.8** — `w.tell() int` is the offset the next byte will have,
counting what is buffered; `w.seek(pos int) ! fs.IoError` flushes and moves the
write position (bytes between the old end and a position past it are zero). A
negative `pos`, or `seek` on a writer made by `append`, traps. *(ADR 1071)*

**std.file.9** — `w.close() ! fs.IoError` flushes and ends the writer, and is
the way to see a failure, and closes the descriptor. A writer that goes out of scope is
flushed and closed by its `drop` (`own.uniq.3`) on every path, a trap included, but a `drop`
cannot report a failure, so write `w.close()?` where the data matters. *(ADR 1071, ADR 1341)*

**std.file.10** — `w.sync() ! fs.IoError` flushes the writer and then asks the
operating system to put the file on the disk (`fs.sync`, `std.fs.38`), so the
data written so far survives a power failure. `close` and `drop` flush but do not
sync. *(ADR 1098)*

**std.file.11** — A write to a handle goes to the file it opened, as with any open file.
A writer made by `create` or `update` that is open when its path is removed keeps writing to
the removed file without an error. A program that reads a file a writer is still buffering
sees only what has been flushed (`std.file.7`). *(ADR 1341)*

**std.file.12** — *(experimental)* `r.read_into(buf List[u8], n int) int ! fs.IoError` reads up to `n` bytes from the
position into `buf`, replaces its contents with them, moves the position past them and returns the count: `n` unless the
file ends, and 0 with an empty `buf` at the end. A loop that passes the same list reads with no new buffer each time. A
read of 262144 bytes or more goes from the file into the list in one call (`std.fs.49`); a smaller one is served as `r.read(n)`
is, so mixing `read` and `read_into` keeps one position. A negative `n` traps. *(ADR 1345)*

**std.file.13** — *(experimental)* `r.read_at(off int, n int) bytes ! fs.IoError` returns up to `n` bytes at byte `off`,
fewer only where the file ends and none past it. It moves nothing: the position and what the reader has buffered stay
as they were, and it is one positioned read (`pread`) on the descriptor the reader holds, so a program that reads many
ranges of one archive opens it once and does not pay `fs.read_range`'s open, size check and close per range. A negative `off` or `n`
traps. *(ADR 1373)*

```ail rules=std.file.13
use std.file

fn main() !
    path := "{fs.temp_dir()}/read-at-example.bin"
    fs.write_bytes(path, b"0123456789")?
    mut r := file.open(path)?
    print(r.read(2)?.len())              # 2
    print(r.read_at(6, 3)?.len())        # 3
    print(r.read_at(8, 9)?.len())        # 2
    print(r.read_at(20, 4)?.len())       # 0
    print(r.tell())                      # 2: unchanged
    r.close()
    fs.remove(path)?
```

```ail rules=std.file.12
use std.file

fn main() !
    path := "{fs.temp_dir()}/read-into-example.bin"
    fs.write_bytes(path, bytes.zeros(600000))?
    mut r := file.open(path)?
    mut buf := List[u8]()
    mut total := 0
    while true
        n := r.read_into(mut buf, 262144)?
        if n == 0
            break
        total += n
    print(total)
    r.close()
    fs.remove(path)?
```

```ail norun rules=std.file.6,std.file.7,std.file.8,std.file.9,std.file.10,std.file.11
use std.file

fn main() !
    mut w := file.create("report.csv")?
    w.write_line("id,name")?
    for i in 0..100000
        w.write_line("{i},row {i}")?
    w.flush()?
    print(w.tell())
    w.close()?
    mut log := file.append("report.log")?
    log.write("done\n")?
    mut patch := file.update("report.csv")?
    patch.seek(3)?
    patch.write("ID")?
```

## Tables of text: `std.csv`

**std.csv.1** — `use std.csv` provides `parse(text str)` and
`parse_sep(text str, sep char)`, each giving `List[List[str]] ! CsvError`:
one list of fields per row. Rows end at `\n` or `\r\n`; a blank line adds no
row; a final newline adds no empty row. A field in double quotes may hold the
separator, line breaks, and `""` for one quote. *(ADR 0626)*

**std.csv.2** — `records(text str) List[Map[str, str]] ! CsvError` reads the
first row as the header and gives each later row as a map from header name to
field. A row whose field count differs from the header's is a `CsvError`.
*(ADR 0626)*

**std.csv.3** — `quote(field str) str` wraps a field in double quotes, and
doubles the quotes inside it, when it holds a comma, a quote or a line break;
otherwise it returns the field. `write(rows List[List[str]]) str` quotes each
field and ends each row with `\n`; a row of one empty field is written as
`""`, because a blank line is no row. *(ADR 0626)*

**std.csv.4** — `write_records(header List[str], recs List[Map[str, str]])
str` writes the header and then each map's values in header order; a key a map
lacks writes as an empty field. *(ADR 0626)*

**std.csv.5** — `CsvError` is an error with `why str` and `row int` (1-based).
An unterminated quote and a record of the wrong width are its causes.
*(ADR 0626)*

**std.csv.6** — A quoted field with no closing quote before the end of the text
fails with `CsvError` and why `unterminated quote`, at the row where it starts.
*(ADR 0783)*

**std.csv.7** — A record whose field count differs from the header's fails with
`CsvError` and why `N fields, the header has M`, where `row` is that record's row.
*(ADR 0783)*

```ail rules=std.csv.6
use std.csv

fn main()
    recs := csv.records("name,age\n\"ann,3\n") else err
        print("{err.why} (row {err.row})")   # unterminated quote (row 2)
        []
    print(recs.len())
```

```ail rules=std.csv.7
use std.csv

fn main()
    recs := csv.records("name,age\nann,3,x\n") else err
        print("{err.why} (row {err.row})")   # 3 fields, the header has 2 (row 2)
        []
    print(recs.len())
```

```ail rules=std.csv.2,std.csv.5
use std.csv

fn main()
    rows := csv.parse("a,\"b") else err
        print("{err.why} (row {err.row})")   # unterminated quote (row 1)
        []
    print(rows.len())
    recs := csv.records("name,age\nann,3,x\n") else err
        print("{err.why} (row {err.row})")   # 3 fields, the header has 2 (row 2)
        []
    print(recs.len())
```
```ail rules=std.csv.1,std.csv.2,std.csv.3,std.csv.4
use std.csv

fn main() !
    rows := csv.parse("a,b\n1,\"x, y\"\n")?
    print(rows[1][1])
    recs := csv.records("name,qty\nbolt,4\n")?
    print(recs[0]["qty"])
    print(csv.write(rows))
```

```ail rules=std.csv.5
use std.csv

fn main()
    rows := csv.parse("a,\"b\n") else err
        print("{err.why}, row {err.row}")
        []
    print(rows.len())
```

**std.csv.8** — `Dialect` has the public fields `sep char`, `quote char`,
`backslash bool`, `eol str` and `always bool`. Details: [below](#more-on-stdcsv8). *(ADR 1259)*

**std.csv.9** — `parse_with(text, d)` and `records_with(text, d)` read as
`parse` and `records` do, with `d.sep` between fields and `d.quote` around
them. Details: [below](#more-on-stdcsv9). *(ADR 1259)*

**std.csv.10** — `quote_with(field, d)`, `row_text(row, d)`,
`write_with(rows, d)` and `write_records_with(header, recs, d)` write as
`quote`, `write` and `write_records` do. Details: [below](#more-on-stdcsv10). *(ADR 1259)*

```ail rules=std.csv.8,std.csv.9,std.csv.10
use std.csv

fn main() !
    rows := csv.parse_with("a;b\n\"x;y\";2\n", csv.semicolon())?
    print(rows[1][0])                     # x;y
    mut d := csv.tsv()
    d.eol = "\r\n"
    print(csv.write_with(rows, d).len())   # 12
```

**std.csv.11** — `write_row(mut w, row, d) ! fs.IoError` writes one row and its
line ending to a `file.Writer` (`std.file.6`), so a table
larger than memory is written as it is produced. *(ADR 1259)*

**std.csv.12** — `open(path)` and `open_with(path, d)` give a `Rows` reader
`! fs.IoError | CsvError`. `r.next()` returns the next row, or `none` at the
end; `r.next_record()` returns it as a map keyed by the first row, read on the
first call. Details: [below](#more-on-stdcsv12). *(ADR 1259)*

```ail norun rules=std.csv.11,std.csv.12
use std.csv
use std.file

fn main() !
    mut w := file.create("out.csv")?
    csv.write_row(mut w, ["name", "qty"], csv.dialect())?
    csv.write_row(mut w, ["bolt", "4"], csv.dialect())?
    w.close()?
    mut r := csv.open("out.csv")?
    while true
        rec := r.next_record()? else break
        print(rec["name"])
```

**std.csv.13** — `col_str`, `col_int`, `col_float` and `col_bool(rec, name)`
read one column of a record `! CsvError` (a missing column, or text that is
not that type, with `row` 0); `col_opt_str`, `col_opt_int`, `col_opt_float` and
`col_opt_bool` give `none` for an empty column. *(ADR 1259)*

**std.csv.14** — `impl CsvRow for T` with no body derives, for a struct whose
fields are `str`, `int`, `float`, `bool` or one of those with `?`:
`T.csv_header() List[str]` (the field names), `t.to_csv_row() List[str]` and
`T.from_csv_row(rec) T ! CsvError`, which reads each field by its name with
`col_*`; `none` is an empty field. Details: [below](#more-on-stdcsv14). *(ADR 1259)*

**std.csv.15** — `read_as[T CsvRow](text)` gives one `T` per row after the
header, and `write_as(items)` writes the header and then each `to_csv_row`;
`read_as_with` and `write_as_with` take a `Dialect`. A row whose column fails
reports its row number. *(ADR 1259)*

```ail rules=std.csv.13,std.csv.14,std.csv.15
use std.csv

struct Item
    name str
    qty int
    note str?

impl csv.CsvRow for Item

fn main() !
    items := csv.read_as[Item]("name,qty,note\nbolt,4,\n")?
    print(items[0].qty)                   # 4
    print(csv.write_as(items).trim())     # name,qty,note and bolt,4,
```

## Configuration files: `std.toml`

**std.toml.1** — `use std.toml` provides `parse(text str) Json ! TomlError`,
which reads a TOML 1.0 document into the `Json` value ([std-json](std-json.md)):
tables are `Obj` (members in document order), arrays are `Arr`, strings are
`Str` and booleans are `Bool`, so `get`, `at`, `as_str` and the other `Json`
accessors read it. *(ADR 0901)*

**std.toml.2** — Basic strings (`"..."`, `"""..."""`) take the escapes `\b \t
\n \f \r \" \\ \uXXXX \UXXXXXXXX`; in a `"""` string a backslash at the end
of a line drops the break and the blanks after it. Literal strings (`'...'`,
`'''...'''`) take no escapes. A line break right after an opening `"""` or
`'''` is dropped. *(ADR 0901)*

**std.toml.3** — Integers (decimal, `0x`, `0o`, `0b`, `_` between digits, a
leading `+` or `-`) and floats read as `Num`, so an integer beyond 2^53 loses
precision. `inf`, `+inf`, `-inf`, `nan`, `+nan` and `-nan` are the
infinite and NaN `Num`s (`std.toml.11`). A date, time or date-time
(`1979-05-27`, `07:32:00`, `1979-05-27 07:32:00Z`) is kept as the `Str` of its
TOML spelling. *(ADR 0901, ADR 1257)*

**std.toml.4** — A key is bare (letters, digits, `_`, `-`), `"quoted"` or
`'literal'`; dots between parts name nested tables (`a.b = 1`). *(ADR 0901)*

**std.toml.5** — `[a.b]` opens a table, creating the tables on its path.
`[[a]]` appends a new table to the array of tables `a`; a path through an array
of tables goes into its last table. *(ADR 0901)*

**std.toml.6** — Arrays may span lines, hold comments and end in a comma, and
may mix types. An inline table `{ k = v, ... }` is a table on one line.
*(ADR 0901)*

**std.toml.7** — A key set twice in a table, a table opened on a name that
holds a value, and a key path through a value that is not a table fail with
`TomlError`. *(ADR 0901)*

**std.toml.8** — `TomlError` is an error with `why str` and `line int`
(1-based, the line where the parser stopped); its text is `WHY (line N)`. An
unterminated string, an invalid escape, an invalid number and a missing value
are further causes. *(ADR 0901)*

```ail rules=std.toml.1,std.toml.2,std.toml.3,std.toml.4,std.toml.5,std.toml.6
use std.toml

fn main() !
    src := "name = \"a\\tb\"\nport = 8080\nlit = 'c:\\x'\nx.y = [1,\n 2, ]\npt = \{ k = true }\n[db]\nhost = \"h\"\n[[db.node]]\nid = 1\n"
    doc := toml.parse(src)?
    print(doc.str("name") else "")
    print(doc.str("lit") else "")
    print(doc.num("port") else 0.0)
    print((doc.get("x") else Json.Null).to_text())
    print((doc.get("pt") else Json.Null).to_text())
    db := doc.get("db") else Json.Null
    print(db.str("host") else "")
    print((db.get("node") else Json.Null).to_text())
```

```ail rules=std.toml.7,std.toml.8
use std.toml

fn main()
    doc := toml.parse("a = 1\na = 2\n") else err
        print(err)   # duplicate key 'a' (line 2)
        Json.Null
    print(doc.to_text())
```

**std.toml.9** — `write(j Json) str ! TomlWriteError` gives TOML text for an
`Obj`: first the members that are values, one `key = value` line each, then
each `Obj` member as a `[a.b]` table and each non-empty array of `Obj`s as one
`[[a]]` table per item, in member order. Details: [below](#more-on-stdtoml9). *(ADR 1257)*

**std.toml.10** — A key is bare when it is not empty and holds only ASCII
letters, digits, `_` and `-`; any other key is written as a basic string. Details: [below](#more-on-stdtoml10). *(ADR 1257)*

**std.toml.11** — A `Str` is a basic string with `"`, `\` and the control
characters escaped (`\n`, `\t`, `\r`, `\b`, `\f`, else `\uXXXX`); it is never
written as a date, so a date read by `parse` is written back as a quoted
string. Details: [below](#more-on-stdtoml11). *(ADR 1257)*

**std.toml.12** — TOML has no null, and the root must be a table: `write`
fails with `TomlWriteError`, an error with `why str` and `path str`, for a
`Null` anywhere (path `a.b`, or `xs[1]` inside an array) and for a root that is
not an `Obj` (path `(root)`). Its text is `WHY (at PATH)`. *(ADR 1257)*

```ail rules=std.toml.9,std.toml.10,std.toml.11,std.toml.12
use std.toml

fn main() !
    doc := Json.Obj([
        JsonMember("name", Json.Str("a\"b")),
        JsonMember("a.b", Json.Num(8000.0)),
        JsonMember("pt", Json.Obj([JsonMember("x", Json.Num(0.25))])),
        JsonMember("rows", Json.Arr([Json.Obj([JsonMember("id", Json.Num(1.0))])])),
    ])
    print(toml.write(doc)?.trim_end())
    bad := toml.write(Json.Obj([JsonMember("a", Json.Null)])) else err
        print(err)   # null has no TOML value: leave the key out (at a)
        ""
    print(bad)
```

**std.toml.13** — A document that TOML 1.0 forbids fails with `TomlError`; it is
never read leniently. Details: [below](#more-on-stdtoml13). *(ADR 1295)*
**std.toml.14** — A table is defined once. Details: [below](#more-on-stdtoml14). *(ADR 1295)*
```ail rules=std.toml.13,std.toml.14
use std.toml

fn show(src str)
    doc := toml.parse(src) else err
        print(err)
        return
    print(doc.to_text())

fn main()
    show("a = 0x_1")             # invalid value '0x_1' (line 1)
    show("a = 1__0")             # invalid value '1__0' (line 1)
    show("a = 1.")               # invalid value '1.' (line 1)
    show("d = 2023-02-29")       # invalid date or time '2023-02-29' (line 1)
    show("s = \"a\u{1}b\"")      # control character in a string (line 1)
    show("[a]\nb = 1\n[a]")      # table 'a' is already defined (line 3)
    show("a = \{ b = 1 }\na.c = 2")    # 'a' is an inline table or a fixed array and cannot be extended (line 2)
    show("[a.b.c]\n[a]\nx = 1")  # {"a":{"b":{"c":{}},"x":1}}
```

## Configuration files: `std.yaml`

**std.yaml.1** — `use std.yaml` provides `parse(text str) Json ! YamlError`,
which reads one YAML 1.2 document, in the subset these rules list, into the
`Json` value ([std-json](std-json.md)): maps are `Obj` (members in document
order, keys always `Str`), lists are `Arr`. An empty document, or one that is
only comments, is `Null`. A leading byte order mark and `\r\n` line ends are
accepted. Maps and lists, block and flow together, nest at most 512 deep;
beyond that `parse` fails. `write` quotes a string that holds a byte order
mark. *(ADR 1090)*

**std.yaml.2** — A block map is `key: value` lines at one indentation; a block
list is `- item` lines. A nested block is indented deeper than its parent; a
list may sit at the same indentation as its key. `- key: v` starts a map
inside a list item, and `- - x` a list. A key is plain, `'single'` or
`"double"` quoted. Flow lists `[a, b]` and maps `{k: v}` may span lines and
nest. Double-quoted strings take the escapes `\0 \a \b \t \n \v \f \r \e \"
\/ \\ \xXX \uXXXX \UXXXXXXXX`; single-quoted strings take `''` for `'`.
*(ADR 1090)*

**std.yaml.3** — A plain scalar is, by the YAML 1.2 core schema: `null`, `Null`,
`NULL`, `~` or empty is `Null`; `true`/`True`/`TRUE` and `false`/`False`/`FALSE`
are `Bool`; decimal integers (a leading `+` or `-`), `0x` and `0o` integers
and floats (`.5`, `1e3`) are `Num`; anything else is `Str`. `yes`, `no`, `on`,
`off` and `1.2.3` are strings. `.inf`, `+.inf`, `-.inf` and `.nan` (also
`.Inf`, `.INF`, `.NaN`, `.NAN`) are the infinite and NaN `Num`s. A quoted
scalar is always a `Str`. An integer beyond 2^53 loses precision.
*(ADR 1090, ADR 1257)*

**std.yaml.4** — `#` starts a comment at the start of a line or after a blank,
outside quotes; `a#b` is not a comment. *(ADR 1090)*

**std.yaml.5** — `key: |` reads the indented lines below it literally; `key:
>` folds a single line break between text lines into a space and keeps a blank
line as a line break. The block ends at the first line indented no deeper than
the key. Chomping: `-` removes the final line break, none keeps one, `+` keeps
the trailing blank lines too. *(ADR 1090)*

**std.yaml.6** — A key set twice in one map fails with `YamlError`. *(ADR 1090)*

**std.yaml.7** — Outside the subset the parser fails with a message that says
what to write instead; it never reads such text another way. Refused: anchors
(`&a`), aliases (`*a`), tags (`!t`), merge keys (`<<`), complex keys (`?`),
directives (`%`), explicit block indentation indicators (`|2`), several
documents in the text, multi-line plain or quoted scalars outside `[...]` and
`{...}` (inside, a line break folds to a space and a blank line to a line
break), and a map that starts on its key's line (`a: b: c`). *(ADR 1090)*

**std.yaml.8** — Indentation is spaces. A tab in the indentation fails.
*(ADR 1090)*

**std.yaml.9** — `---` may start the document and `...` may end it; nothing but
comments and blank lines may follow `...`. *(ADR 1090)*

**std.yaml.10** — `YamlError` is an error with `why str` and `line int`
(1-based, the line where the parser stopped); its text is `WHY (line N)`.
*(ADR 1090)*

```ail rules=std.yaml.1,std.yaml.2,std.yaml.3,std.yaml.4,std.yaml.5,std.yaml.9
use std.yaml

fn main() !
    src := [
        "---",
        "name: demo   # a comment",
        "port: 8080",
        "flag: no",
        "tags: [a, \"b c\"]",
        "build:",
        "  - name: test",
        "    run: |",
        "      make",
        "      make test",
        "...",
        "",
    ].join("\n")
    doc := yaml.parse(src)?
    print(doc.str("name") else "")
    print(doc.num("port") else 0.0)
    print(doc.str("flag") else "")
    print((doc.get("tags") else Json.Null).to_text())
    print((doc.get("build") else Json.Null).to_text())
```

```ail rules=std.yaml.6,std.yaml.7,std.yaml.8,std.yaml.10
use std.yaml

fn main()
    for src in ["a: 1\na: 2\n", "base: &b 1\n", "a:\n\tb: 1\n"]
        doc := yaml.parse(src) else err
            print(err)   # duplicate key 'a' (line 2), then the anchor and tab errors
            Json.Null
        print(doc.to_text())
```

**std.yaml.11** — `write(j Json) str` gives YAML text in block style: a map is
`key: value` lines, a list is `- item` lines, two spaces a level, in member
order, and the text ends in a line break. A map in a list starts on the
dash's line (`- key: v`). Details: [below](#more-on-stdyaml11). *(ADR 1257)*

**std.yaml.12** — A `Str` is written plain when reading it back gives the same
string, and in `"..."` otherwise: empty or with outer blanks, one that
resolves to another type (`"no"`, `"3"`, `"null"`), one that starts with an
indicator (`-?:,[]{}#&*!|>'"%@` or `` ` `` or `.`), holds `: ` or ` #`, ends in
`:`, holds a control character (U+0000-U+001F, U+007F-U+009F), U+2028, U+2029,
U+FEFF, U+FFFE or U+FFFF, or, inside `[...]` or `{...}`, holds `,[]{}`.
`yes`, `no`, `on` and `off` in any case are quoted too, for readers that take
them as booleans. Keys follow the same rule. Inside quotes `"`, `\` and those
control and special characters are escaped. A string with a line break is written on one
line with `\n`. *(ADR 1257)*

**std.yaml.13** — A `Num` that is whole and below 1e15 in size is written
without a fraction; infinity and NaN are `.inf`, `-.inf` and `.nan`.
`parse(write(j))` has the value of `j`. *(ADR 1257)*

**std.yaml.14** — `write` never fails: every `Json` value has a YAML text.
Comments, anchors and block scalars are not written. *(ADR 1257)*

```ail rules=std.yaml.11,std.yaml.12,std.yaml.13,std.yaml.14
use std.yaml

fn main() !
    doc := Json.Obj([
        JsonMember("name", Json.Str("no")),
        JsonMember("n", Json.Num(3.0)),
        JsonMember("tags", Json.Arr([Json.Str("a"), Json.Str("b c")])),
        JsonMember("rows", Json.Arr([Json.Obj([JsonMember("id", Json.Num(1.0))])])),
    ])
    text := yaml.write(doc)
    print(text.trim_end())
    print(yaml.parse(text)?.to_text() == doc.to_text())
```

**std.yaml.15** — Text YAML 1.2 forbids fails with `YamlError`. Details: [below](#more-on-stdyaml15). *(ADR 1295)*
```ail rules=std.yaml.15
use std.yaml

fn show(src str)
    doc := yaml.parse(src) else err
        print(err)
        return
    print(doc.to_text())

fn main()
    show("[a,, b]")                # empty entry before ',' (line 1)
    show("a: [-, b]")              # a lone '-' in a flow collection must be quoted (line 1)
    show("k: [a,\nb]")             # a flow collection must be indented more than its key (line 2)
    show("a: |\n   \n  x\n")       # a blank line is indented more than the first line of the block (line 3)
    show("a: |+\n  x\n\nb: 1\n")   # {"a":"x\n\n","b":1}
    show("a:\tb")                  # {"a":"b"}
    show("...\n")                  # null
```

## Key-value files: `std.kv`

**std.kv.1** — `use std.kv` provides `open(path str) Store ! fs.IoError | KvError`,
which opens the store kept in the file `path` and makes it when the file is
missing or empty. A `Store` is a `unique struct` (`own.uniq.1`): a file has one
handle at a time. The keys are `str` and the values `bytes`; `close(move self)`
ends the use, and dropping the store does the same, because nothing is
buffered. *(ADR 1098)*

**std.kv.2** — `get(key) bytes?`, `has(key) bool`, `keys() List[str]` and
`len() int` read the store from memory and do no file access. `keys` lists
each key in the order it was first set since it was last removed. Any `str`
is a key, the empty string too; any `bytes` is a value, empty ones too.
*(ADR 1098)*

**std.kv.3** — `set(mut self, key, value bytes) ! fs.IoError | KvError` gives
the key the value, and `remove(mut self, key) bool ! fs.IoError | KvError`
deletes it and is true when the key had a value (nothing is written when it
had none). The change is in the file when the call returns; when the call
fails the store is as it was. A value of 4 GiB or more fails with `KvError`.
*(ADR 1098)*

**std.kv.4** — A change is made with an ordinary file write: it survives the
program stopping, crashing or being killed, but is not yet on the disk, so a
power failure may lose the last changes. `sync(self) ! fs.IoError` asks the
operating system to put the file on the disk (`fs.sync`, `std.fs.38`); after it
returns, every change made so far survives a power failure. Call it after the
changes that matter, not after each one: it is slow. `compact` syncs the new log
before it renames it into place. *(ADR 1098)*

**std.kv.5** — The file is a log: a 7-byte header `AILKV1\n`, then one record
per change (key length and value length as 4-byte little-endian integers, the
key, the value, and the CRC-32 of those bytes; a value length of `0xFFFFFFFF`
and no value mean removal). `open` replays the records in order and stops at
the first record that is cut short or fails its checksum; it cuts the file back
to the end of the last good record, so a stop in the middle of a change loses
that change and nothing before it. *(ADR 1098)*

**std.kv.6** — A non-empty file that does not start with the header, or with
the start of it, is not a store: `open` fails with `KvError` and leaves the
file alone. *(ADR 1098)*

**std.kv.7** — `compact(mut self) ! fs.IoError | KvError` rewrites the log
with one record per key. It writes `PATH.compact` and renames it over the
file (`std.fs.11`), so a stop leaves the old log or the new one whole. The new
file has the store's permission bits (`std.fs.28`); on Windows, where a file
has no such bits beyond read-only, who may read it is what the access list of
its folder gives a new file, and an access list set on the old file itself is
not carried over. What was at `PATH.compact`
is removed first, and a store opened through a symbolic link rewrites the file
the link names (`PATH` above is that file). `set` and
`remove` compact by themselves when the log holds more than 1 MiB of replaced
or removed records and more of them than live ones. *(ADR 1098)*

**std.kv.8** — A store is held in memory: its memory is the keys and values
together, so it suits small data. *(ADR 1098)*

**std.kv.9** — `KvError` is an error with `why str`; its text is `why`.
*(ADR 1098)*

**std.kv.10** — `scan(prefix str) List[str]` lists the keys that start with
`prefix` (`""` lists all), and `range(lo, hi str) List[str]` the keys `k` with
`lo <= k < hi`; both are sorted and read memory only. *(ADR 1265)*

**std.kv.11** — `kv.batch() Batch` makes an empty batch; `Batch.set(mut self,
key, value bytes)` and `Batch.remove(mut self, key)` add changes to it, and
`len() int` counts them. Nothing is written until `Store.apply`. *(ADR 1265)*

**std.kv.12** — `apply(mut self, b Batch) ! fs.IoError | KvError` writes all of
the batch's changes as one record: a `klen` of `0xFFFFFFFF`, the body length,
the changes (each as in `std.kv.5` but with no checksum of its own) and one
CRC-32 of all of it. Details: [below](#more-on-stdkv12). *(ADR 1265)*

**std.kv.13** — `open` treats a batch record like any record: one that is cut
short or fails its checksum, and everything after it, is cut off the file.
*(ADR 1259)*

**std.kv.14** — `compact` writes one plain record per key, so the log of a
compacted store holds no batch record. *(ADR 1265)*

```ail rules=std.kv.10,std.kv.11,std.kv.12,std.kv.13,std.kv.14
use std.kv

fn main() !
    dir := fs.make_temp_dir("ail-kv-doc-")?
    path := "{dir}/shop.kv"
    mut s := kv.open(path)?
    s.set("cart:1", b"pen")?
    s.set("cart:2", b"ink")?
    s.set("user:1", b"al")?
    print(s.scan("cart:").join(","))            # cart:1,cart:2
    print(s.range("a", "d").join(","))          # cart:1,cart:2
    mut b := kv.batch()
    b.remove("cart:1")
    b.set("order:1", b"pen,ink")
    s.apply(b)?                                 # both changes or neither
    print(s.keys().sorted().join(","))          # cart:2,order:1,user:1
    s.compact()?
    s.close()
    mut again := kv.open(path)?
    print(again.scan("").len())                 # 3
    again.close()
    fs.remove(path)?
    fs.remove(dir)?
```

```ail rules=std.kv.1,std.kv.2,std.kv.3,std.kv.4,std.kv.8
use std.kv

fn main() !
    dir := fs.make_temp_dir("ail-kv-doc-")?
    path := "{dir}/settings.kv"
    mut s := kv.open(path)?
    s.set("name", "demo".to_bytes())?
    s.set("blob", b"\x01\x02")?
    s.sync()?                               # on the disk, not only in the file cache
    print(s.len())                          # 2
    print(s.remove("blob")?)                # true
    s.close()
    mut again := kv.open(path)?             # the change is still there
    print((again.get("name") else b"").text())   # demo
    print(again.keys().join(","))           # name
    again.close()
    fs.remove(path)?
    fs.remove(dir)?
```

```ail rules=std.kv.5,std.kv.7
use std.kv

fn main() !
    dir := fs.make_temp_dir("ail-kv-doc-")?
    path := "{dir}/log.kv"
    mut s := kv.open(path)?
    s.set("k", b"1")?
    s.set("k", b"22")?
    s.close()
    fs.append_bytes(path, b"\x05\x00")?     # a change cut short by a stop
    mut again := kv.open(path)?             # the unfinished record is dropped
    print((again.get("k") else b"").text()) # 22
    again.compact()?
    print(fs.metadata(path)?.size)          # 22: header and one record
    again.close()
    fs.remove(path)?
    fs.remove(dir)?
```

```ail rules=std.kv.6,std.kv.9
use std.kv

fn try_open(path str)
    s := kv.open(path) else err
        print(err)                          # not a std.kv file (bad header)
        return
    print(s.len())

fn main() !
    dir := fs.make_temp_dir("ail-kv-doc-")?
    path := "{dir}/notes.txt"
    fs.write_text(path, "just text")?
    try_open(path)
    fs.remove(path)?
    fs.remove(dir)?
```

## SQL databases: `std.db`

**std.db.1** — `use std.db` (or no `use`, `std.use.4`) provides
`open(path str) Db ! DbError`, which opens the database kept in the file
`path` and makes it when the file is missing or empty, and `memory() Db`, a
database that lives only in memory (`open(":memory:")` is the same). A `Db`
is a `unique struct` (`own.uniq.1`): a file has one handle at a time.
`close(move self)` ends the use; dropping the handle does the same. The
engine is written in AIL over `std.fs` and behaves the same on every target.
*(ADR 1207)*

**std.db.2** — `CREATE` and `DROP` of tables and indexes change the schema; without `IF [NOT] EXISTS` a repeat or missing name fails with kind `Schema`. Details: [Schema and statements](#schema-and-statements). *(ADR 1207)*

**std.db.3** — `exec(mut self, sql str, params List[Value]) int ! DbError`
runs the statements of `sql`, separated by `;`, and returns the number of rows
they inserted, changed or deleted. `query(self, sql str, params List[Value])
List[Row] ! DbError` runs exactly one `SELECT` and returns its rows. Each `?`
in the text takes the next value of `params` in order and `?N` takes value
`N` (from 1); a parameter is a value, never SQL text, so it cannot change the
statement. When the number of parameters and values differ, or `query` gets
another statement, the call fails with kind `Usage` and runs nothing. Named
parameters (`:name`) are a `Syntax` error. *(ADR 1207)*

**std.db.4** — A `Value` is `Null`, `Int(n int)`, `Real(x float)`,
`Text(s str)` or `Blob(b bytes)`; in a `List[Value]` argument the variants
need no `db.Value.` prefix (`type.enum.3`): `[Text("ann"), Int(31)]`. A `Row`
has `columns List[str]` and `values List[Value]`, in the order of the SELECT
list. `r.get(col) Value` reads a column by name (exact, then ignoring case,
as `r.index(col) int?` finds its place);
a name that is not a column stops the program, like `m[k]` on a missing key.
`r.int(col) int?`, `r.float(col) float?` (from a REAL or an INTEGER),
`r.str(col) str?`, `r.bytes(col) bytes?` and `r.bool(col) bool?` (an INTEGER
other than 0 is true) are `none` when the value is NULL or of another type;
`r.is_null(col)` tests for NULL. `r.to_json()` is the row as a JSON object, so a
struct with `impl FromJson` reads it with `T.from_json(r.to_json())?` (an
INTEGER becomes a JSON number, exact up to 2^53, and a BLOB base64 text). A row
prints as that JSON text, and a value as SQL shows it (`NULL`, `42`, `2.5`, the
text, `X'0102'`). *(ADR 1207)*

**std.db.5** — Columns are typed strictly: a wrong type fails with kind `Mismatch`, a broken `NOT NULL` or unique key with kind `Constraint`. Details: [Column types and constraints](#column-types-and-constraints). *(ADR 1207)*

**std.db.6** — Statements other than queries, changes, schema and transaction statements are `Syntax` errors. Details: [Schema and statements](#schema-and-statements). *(ADR 1207)*

**std.db.7** — `INSERT` takes `VALUES` rows or `DEFAULT VALUES`, with `OR IGNORE` and `OR REPLACE`; `last_id() int` is the last row id. Details: [INSERT and file layout](#insert-and-file-layout). *(ADR 1207)*

**std.db.8** — `UPDATE t SET col = expr, ... [WHERE cond]` sets the columns of
each row where `cond` is true; the expressions see the row as it was. `DELETE
FROM t [WHERE cond]` deletes them. Both return the number of rows. *(ADR 1207)*

**std.db.9** — `SELECT` has joins, `WHERE`, `GROUP BY`, `HAVING`, `ORDER BY`, `LIMIT` and the usual aggregates; subqueries and `UNION` are `Syntax` errors. Details: [SELECT](#select). *(ADR 1207)*

**std.db.10** — Expressions and scalar functions follow SQLite; a comparison with NULL is NULL, and INTEGER overflow fails with kind `Mismatch`. Details: [Expressions and functions](#expressions-and-functions). *(ADR 1207)*

**std.db.11** — A statement runs whole or not at all; `begin`, `commit` and `rollback` group statements, and misuse fails with kind `Transaction`. Details: [Transactions](#transactions). *(ADR 1207)*

**std.db.12** — The file is a checksummed log that `open` replays; `sync` and `compact` keep it durable and small. Details: [INSERT and file layout](#insert-and-file-layout). *(ADR 1207)*

**std.db.13** — A non-empty file that does not start with the header, or
with the start of it, is not a database: `open` fails with kind `Corrupt` and
leaves the file alone. *(ADR 1207)*

**std.db.14** — The whole database is held in memory: its memory is about
the size of its rows, so it suits data smaller than the machine's memory.
*(ADR 1207)*

**std.db.15** — `DbError` is an error with `kind DbKind` and `why str`; its
text is `why`. `DbKind` is `Syntax`, `Schema`, `Constraint`, `Mismatch`,
`Usage`, `Transaction`, `Io` or `Corrupt`: test it with `err.kind ==
Constraint`, never the text. *(ADR 1207)*

**std.db.16** — A WHERE that is `col = value`, alone or under AND, on the row
id or a one-column unique key, reads only the matching row; a join `ON
a.x = b.y` builds a map of the second table, so neither scans every row.
Other conditions scan the table. *(ADR 1207)*

```ail rules=std.db.1,std.db.2,std.db.3,std.db.4,std.db.6,std.db.7,std.db.14
fn main() !
    mut d := db.memory()
    d.exec("CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT NOT NULL, age INTEGER)", [])?
    d.exec("INSERT INTO users (name, age) VALUES (?, ?), (?, ?)", [Text("ann"), Int(31), Text("bob"), Null])?
    print(d.last_id())                       # 2
    for r in d.query("SELECT id, name, age FROM users ORDER BY name", [])?
        print("{r.int("id") else 0} {r.str("name") else ""} {r.int("age") else -1}")
    print(d.tables())                        # ["users"]
    d.close()
```

```ail rules=std.db.5,std.db.15
fn main() !
    mut d := db.memory()
    d.exec("CREATE TABLE t (email TEXT UNIQUE, n INTEGER)", [])?
    d.exec("INSERT INTO t VALUES ('a@x', 1)", [])?
    dup := d.exec("INSERT INTO t VALUES ('a@x', 2)", []) else err
        print(err)                           # UNIQUE constraint failed: t.email (std.db.5)
        print(err.kind == Constraint)        # true
        0
    bad := d.exec("INSERT INTO t VALUES ('b@x', 'two')", []) else err
        print(err.kind.name())               # Mismatch
        0
    print(dup + bad)                         # 0: neither row went in
    d.exec("INSERT OR REPLACE INTO t VALUES ('a@x', 3)", [])?
    rows := d.query("SELECT n FROM t", [])?
    print(rows[0].int("n") else 0)           # 3
```

```ail rules=std.db.8,std.db.9,std.db.10,std.db.16
fn main() !
    mut d := db.memory()
    d.exec("""
        CREATE TABLE dept (id INTEGER PRIMARY KEY, name TEXT);
        CREATE TABLE emp (id INTEGER PRIMARY KEY, dept INTEGER, pay INTEGER);
        INSERT INTO dept (name) VALUES ('eng'), ('ops');
        INSERT INTO emp (dept, pay) VALUES (1, 100), (1, 120), (2, 90), (NULL, 50)
        """, [])?
    print(d.exec("UPDATE emp SET pay = pay + 10 WHERE dept = ?", [Int(2)])?)    # 1
    rows := d.query("""
        SELECT dept.name AS team, COUNT(*) AS n, SUM(emp.pay) AS total
        FROM emp LEFT JOIN dept ON emp.dept = dept.id
        GROUP BY dept.name ORDER BY total DESC
        """, [])?
    for r in rows
        print(r)
    print(d.exec("DELETE FROM emp WHERE pay < 60 OR dept IS NULL", [])?)       # 1
```

```ail rules=std.db.11,std.db.12,std.db.13
fn main() !
    dir := fs.make_temp_dir("ail-db-doc-")?
    path := "{dir}/app.db"
    mut d := db.open(path)?
    d.exec("CREATE TABLE kv (k TEXT PRIMARY KEY, v INTEGER)", [])?
    d.begin()?
    d.exec("INSERT INTO kv VALUES ('a', 1)", [])?
    d.rollback()?                            # the insert is undone
    d.begin()?
    d.exec("INSERT INTO kv VALUES ('b', 2)", [])?
    d.commit()?                              # one record in the file
    d.sync()?
    d.close()
    mut again := db.open(path)?
    print(again.query("SELECT k FROM kv", [])?.len())   # 1
    again.compact()?
    again.close()
    fs.write_text("{dir}/notes.txt", "just text")?
    if other := db.open("{dir}/notes.txt")
        other.close()
    else err
        print(err.kind.name())               # Corrupt
    fs.remove("{dir}/notes.txt")?
    fs.remove(path)?
    fs.remove(dir)?
```

### `std.db` reference

The detail behind `std.db.2`, `std.db.5` to `std.db.7` and `std.db.9` to `std.db.12`. *(ADR 1207)*

#### Schema and statements

`CREATE TABLE`, `CREATE INDEX`, `DROP TABLE` and `DROP INDEX`
change the schema; `IF NOT EXISTS` and `IF EXISTS` make the repeat or the
missing name a no-op, and without them it fails with kind `Schema`. Table,
column and index names are matched without regard to case; quote a name that
is an SQL keyword (`"order"`, `` `order` ``, `[order]`). `tables() List[str]`
lists the tables in the order they were made.

The statements are `SELECT`, `INSERT`, `UPDATE`, `DELETE`,
`CREATE TABLE`, `CREATE [UNIQUE] INDEX`, `DROP TABLE`, `DROP INDEX`, `BEGIN`,
`COMMIT` (or `END`) and `ROLLBACK`. Any other statement (`ALTER`, `PRAGMA`,
`CREATE VIEW`, ...) is a `Syntax` error that names the ones std.db runs.
`--` and `/* */` are comments.

#### Column types and constraints

Columns are typed strictly. A declared type is INTEGER when its
name contains `INT` or `BOOL`, TEXT when it contains `CHAR`, `CLOB`, `TEXT`,
`STRING`, `DATE`, `TIME`, `UUID` or `JSON`, BLOB for `BLOB`, `BINARY` or
`BYTEA`, REAL for `REAL`, `FLOA`, `DOUB`, `NUMERIC` or `DECIMAL`, and ANY when
it is missing or `ANY`; any other name is a `Syntax` error. An INTEGER column
takes a REAL with no fraction as the INTEGER, a REAL column takes an INTEGER
as the REAL, and any other value of the wrong type fails with kind `Mismatch`;
nothing is converted from or to text. A single-column INTEGER `PRIMARY KEY` is
the row id: an insert without it (or with NULL) gets one more than the largest
id the table has had, so ids are never reused. Any other `PRIMARY KEY`,
`UNIQUE` (on a column or `UNIQUE (a, b)`) and `CREATE UNIQUE INDEX` are unique
keys: two rows may not have the same values in them, except where a value is
NULL. `PRIMARY KEY` columns are `NOT NULL`. A `NOT NULL` or key that would be
broken fails with kind `Constraint` and the message SQLite gives (`NOT NULL
constraint failed: users.name`, `UNIQUE constraint failed: users.email`).
`DEFAULT` takes a constant. `REFERENCES` is recorded but not checked, as in
SQLite without `PRAGMA foreign_keys`; its `ON DELETE` actions, `CHECK`,
`COLLATE` and generated columns are `Syntax` errors.

#### SELECT

`SELECT [DISTINCT] items [FROM t [AS a] [[LEFT] JOIN u [AS b]
ON cond | CROSS JOIN u | , u]...] [WHERE cond] [GROUP BY exprs] [HAVING cond]
[ORDER BY expr [ASC|DESC], ...] [LIMIT n [OFFSET m]]`. An item is `*`, `t.*`
or an expression with an optional alias; a result column is named by its
alias, else by its column name, else by its text. ORDER BY takes an alias or
a 1-based result position. Without ORDER BY the rows come in the order they
were inserted. Values order NULL first, then numbers by value, text by its
bytes, blobs by their bytes; DESC reverses that. A name that two tables have
must be written `t.col`. The aggregates are `COUNT(*)`, `COUNT(x)`, `SUM`,
`TOTAL`, `AVG`, `MIN`, `MAX` and `GROUP_CONCAT(x [, sep])`, each with an
optional `DISTINCT`; they skip NULLs, `SUM`, `AVG`, `MIN` and `MAX` of no
values are NULL and `COUNT` is 0. With no GROUP BY, a SELECT with an aggregate
gives one row. Subqueries, `UNION`, `RIGHT` and `FULL` joins and `USING` are
`Syntax` errors.

#### Expressions and functions

Expressions have literals (`42`, `2.5`, `'it''s'`,
`X'0102'`, `NULL`, `TRUE`, `FALSE`), `?`, columns, `+ - * / %`, `||` (joins
text), `= == != <> < <= > >=`, `IS [NOT]`, `IS NULL`, `[NOT] IN (...)`,
`[NOT] LIKE` (`%` and `_`, ASCII case ignored), `[NOT] BETWEEN`, `AND`, `OR`,
`NOT`, `CASE` and `CAST(x AS type)`. A comparison with NULL is NULL, and a
WHERE that is NULL drops the row. INTEGER arithmetic stays INTEGER and fails
with kind `Mismatch` on overflow; `/` and `%` by zero give NULL; `/` rounds
toward zero. Arithmetic on TEXT or BLOB, and a condition that is TEXT, fail
with kind `Mismatch`. The functions are `lower`, `upper`, `length`, `abs`,
`round(x [, digits])`, `substr(s, start [, len])`, `trim`, `ltrim`,
`rtrim`, `replace`, `instr`, `coalesce`, `ifnull`, `nullif`, `typeof`, and
`min` and `max` of two or more values; another name fails with kind `Usage`.
Time functions and `CURRENT_TIMESTAMP` are `Syntax` errors: pass the time as a
parameter.

#### Transactions

Each statement runs whole or not at all: when one fails, the
rows it changed are put back. `begin(mut self) ! DbError` starts a
transaction; `commit` keeps its changes as one record of the file and
`rollback` undoes them (`BEGIN`, `COMMIT` and `ROLLBACK` in `exec` do the same).
A failed statement inside a transaction leaves the transaction open with the
earlier changes. A second `begin`, and `commit` or `rollback` with none open,
fail with kind `Transaction`. Dropping or closing the handle with a
transaction open drops its changes. `in_transaction() bool` tells. Group
many inserts in one transaction: outside one, each statement is one write to
the file.

#### INSERT and file layout

`INSERT INTO t (cols) VALUES (...), (...)` inserts each row;
columns left out take their `DEFAULT`, or NULL. `INSERT INTO t VALUES (...)`
gives every column in table order, and `DEFAULT VALUES` none. `INSERT OR
IGNORE` skips a row that would break a unique key or the row id; `INSERT OR
REPLACE` deletes the rows it would clash with first. `last_id() int` is the row
id of the last row inserted (0 before any). `INSERT ... SELECT`, `ON CONFLICT`
and `RETURNING` are `Syntax` errors.

The file is a log: the 7 bytes `AILDB1\n`, then one record per
statement or transaction that changed something (its length as a 4-byte
little-endian integer, the changes, and their CRC-32). `open` replays the
records and stops at the first that is cut short or fails its checksum; it
cuts the file back to the end of the last good record, so a stop in the middle
of a write loses that statement or transaction and nothing before it. A
change survives the program stopping or being killed when the call returns;
`sync(self) ! DbError` puts it on the disk, so it survives a power failure
too. `compact(mut self) ! DbError` rewrites the log with one change per
table, index and row through `PATH.compact` and a rename, and `exec` does it by
itself when the log holds more than four changes per live row plus 1000. When
a write to the file fails, the handle refuses every later call with kind `Io`
until the database is opened again.

## Integers of any size: `std.bigint`

**std.bigint.1** — `use std.bigint` provides `struct BigInt`, an integer of
any size. Its operations never overflow; they are limited by memory only.
*(ADR 0902)*

**std.bigint.2** — `from_int(n int) BigInt` and `parse(text str) BigInt !
BigIntError`. `parse` takes decimal digits with an optional leading `-` or
`+`; leading zeros are allowed and `-0` is zero. *(ADR 0902)*

**std.bigint.3** — `BigInt.to_text() str` is the decimal text with a leading
`-` for a negative value. It is also the text form (`trait.std.3`), so
`print(b)` and `"{b}"` show the number. `BigInt.as_int() int?` is `none` when
the value does not fit in an `int`. *(ADR 0902, ADR 1124)*

**std.bigint.4** — `a + b`, `a - b`, `a * b` and `-a` on two `BigInt`s give a
`BigInt` (`trait.op.1`); the method forms `a.add(b)`, `a.sub(b)`, `a.mul(b)`
and `a.negate()` are the same. `abs()` gives a `BigInt`. `BigInt` implements
`Ord` by value: `cmp(o)` gives an `Ordering`, and `== != < <= > >=` compare
two values (`trait.std.1–2`). Mixing a `BigInt` and an `int` in one operator
is an error (`trait.op.3`): convert with `bigint.from_int(n)`. `b.to_int()` has
the certain fix `b.as_int()`, which gives an `int?`. *(ADR 0902, ADR 1124,
ADR 1169)*

**std.bigint.5** — `divmod(o) QuoRem ! BigIntError` divides toward zero:
`quo` is the quotient and `rem` has the sign of the dividend, so
`quo * o + rem` is the dividend. *(ADR 0902)*

**std.bigint.6** — `pow(n int) BigInt ! BigIntError` is `self` to the power
`n >= 0`; `pow(0)` is 1. *(ADR 0902)*

**std.bigint.7** — `factorial(n int) BigInt ! BigIntError` is `n!` for `n >= 0`.
*(ADR 0902)*

**std.bigint.8** — `is_zero()` and `is_negative()` give `bool`; zero is never
negative. *(ADR 0902)*

**std.bigint.9** — `BigIntError` is an error with `why str`. Its causes are `no
digits`, `invalid digit 'C'`, `division by zero`, `negative exponent` and
`negative factorial`. *(ADR 0902)*

**std.bigint.10** — `a / b` and `a % b` are `divmod`'s `quo` and `rem`
(`std.bigint.5`). A zero divisor traps, as `int` division does
(`expr.arith.3`); `divmod` returns `BigIntError` instead. *(ADR 1124)*

```ail rules=std.bigint.1,std.bigint.2,std.bigint.3,std.bigint.4,std.bigint.5,std.bigint.6,std.bigint.7,std.bigint.8,std.bigint.9,std.bigint.10
use std.bigint

fn main() !
    a := bigint.parse("123456789012345678901234567890")?
    b := bigint.from_int(-7)
    print(a + b)         # 123456789012345678901234567883
    print(a * b)         # -864197523086419752308641975230
    print(-b)            # 7
    print(a.cmp(b))      # Ordering.Greater
    print(a > b)         # true
    print("{a / b} {a % b}")
    qr := a.divmod(b)?
    print("{qr.quo.to_text()} {qr.rem.to_text()}")
    print(bigint.from_int(2).pow(70)?.to_text())
    print(bigint.factorial(25)?.to_text())
    print(a.as_int() else 0)
    print(b.is_zero() or not b.is_negative())
    bad := bigint.parse("1x") else err
        print(err)   # invalid digit 'x'
        b
    print(bad.to_text())
```

**std.bigint.11** — *(experimental)* `a.bit_and(b)`, `a.bit_or(b)`, `a.bit_xor(b)` and `a.bit_not()` act on the infinite
two's complement form of the values: a negative number has an infinite run of one bits above its magnitude's complement,
so `(-1).bit_and(x)` is `x` and `a.bit_not()` is `-a - 1`. The result is a `BigInt`. *(ADR 1387)*

**std.bigint.12** — *(experimental)* `a.shl(n int) BigInt ! BigIntError` is `a * 2^n`, and `a.shr(n int) BigInt ! BigIntError` is
`floor(a / 2^n)`, the arithmetic shift: a negative value rounds toward negative infinity, so `(-7).shr(3)` is `-1`. A
negative `n` is the error `negative shift`. The limbs of a `BigInt` are decimal, so these convert the magnitude to
32-bit words and back, one pass each; a pair of values that fit an `int` skips that for the operations of
`std.bigint.11`. *(ADR 1387)*

```ail rules=std.bigint.11,std.bigint.12
use std.bigint

fn main() !
    a := bigint.parse("123456789012345678901234567890")?
    print(a.bit_and(bigint.from_int(255)))      # 210
    print(a.shl(10)?)                           # 126419751948641975194864197519360
    print(bigint.from_int(-7).shr(3)?)          # -1
    print(bigint.from_int(5).bit_not())         # -6
```

## Command-line arguments: `std.args`

**std.args.1** — `use std.args` provides the spec makers `flag(name, short,
help)` for a switch and `opt(name, short, help, default)` for an option that
takes a value. `short` is one letter or `""`. *(ADR 0627)*

**std.args.2** — `pos(name, help)` is a required positional word; the
positionals are taken in the order the specs list them. `rest(name, help)`
allows any number of further positionals, which `Args.rest` returns. Without a
`rest` spec, an extra word is an error. A `Spec`'s `kind` is the `SpecKind`
of the maker that made it: `Flag`, `Opt`, `Pos` or `Rest`. *(ADR 0627,
ADR 1068)*

**std.args.3** — `parse(name str, about str, specs List[Spec], words
List[str]) Args ! ArgsError` reads `words` (usually `env.args()`). `--NAME` and
`-S` set a switch; `--NAME V`, `--NAME=V` and `-S V` set an option; a bare `--`
makes every later word a positional; a lone `-` is a positional. *(ADR 0627)*

**std.args.4** — `Args.flag(name) bool` says whether the switch was given;
`Args.get(name) str` gives an option's value (its default when absent) or a
positional's word; `Args.rest` is the list of words past the named positionals.
*(ADR 0627)*

**std.args.5** — `--help` and `-h` print the usage text and exit with status 0.
`usage(name, about, specs) str` returns that text: a `usage:` line, the
`about` line, and one line per argument with its help and default. *(ADR 0627)*

**std.args.6** — `ArgsError` is an error with `why str` and `usage str`; its
display text is both. Causes: an unknown option, an option without its value,
a value given to a switch, a missing positional, an extra positional.
*(ADR 0627)*

```ail rules=std.args.6
use std.args

fn why(words List[str]) str
    spec := [args.flag("verbose", "v", "more output"), args.opt("out", "o", "output", "a.txt"), args.pos("input", "file")]
    a := args.parse("tool", "demo", spec, words) else err
        return err.why
    print(a.get("input"))
    return "ok"

fn main()
    print(why(["--nope", "in.txt"]))       # unknown option --nope
    print(why(["--verbose=yes", "in.txt"]))  # --verbose takes no value
    print(why(["in.txt", "--out"]))        # --out needs a value
    print(why(["in.txt", "extra"]))        # unexpected argument extra
    print(why([]))                         # missing INPUT
    print(why(["in.txt"]))                 # in.txt, then ok
```

**std.args.7** — `impl FromArgs for Opts` on a struct derives
`Opts.parse(name, about, words) Opts ! ArgsFailure`. A field is a switch
(`bool`), an option (`str?`, `int?` or `float?`; `none` when absent), the rest
(`List[str]`) or a required positional (`str`, `int` or `float`, in field
order). The field's `##` comment (`ct.derive.5`) is its help. A switch or
option has the short name of its first letter unless an earlier one has it or
it is `h`. An `int` or `float` word that doesn't parse, and everything
`args.parse` rejects, is an `ArgsFailure` (an error with `why str` and
`usage str`, like `ArgsError`); any other field type is a `DeriveError` at the
`impl`. *(ADR 0777)*

**std.args.8** — `Args.has(name)` says whether an option or positional was
given; `Args.opt(name) str?`, `Args.opt_int(name) int?` and
`Args.opt_float(name) float?` give `none` when it was absent (or, for the
numbers, isn't one); `Args.int(name) int ! ArgsError` and
`Args.float(name) float ! ArgsError` fail on text that isn't a number. The
derive calls them. *(ADR 0777)*

**std.args.9** — `command(name, help, specs) Command` makes a subcommand.
`parse_commands(name, version, about, cmds, words) Parsed ! ArgsError` takes
the first word as the command name and parses the rest against that command's
specs, as `parse` does; `Parsed.command` is the name and `Parsed.opts` the
`Args`. `--help`, `-h` and `help` print `commands_usage(name, version, about,
cmds)`, the command list, and exit 0; `help CMD` and `CMD --help` print that
command's usage. No word, or a word that names no command, is an `ArgsError`.
`parse_commands_in` is the same with the environment given (std.args.10).
*(ADR 1231)*

**std.args.10** — `Spec.from_env(key) Spec` names environment variable `key`
as the fallback for an option or switch. The command line wins over the
variable, and the variable wins over the default. An option takes the
variable's text and counts as given (`Args.has`); a switch is on when the
variable is `1`, `true`, `yes` or `on` in any case. `usage` marks it
`(env KEY)`. `parse` and `parse_commands` read the process environment;
`parse_in` and `parse_commands_in` take it as a `Map[str, str]`. Positionals
and the rest spec have no fallback. *(ADR 1231)*

**std.args.11** — `parse_versioned(name, version, about, specs, words)`,
`parse_in` and `parse_commands` with a non-empty `version` accept `--version`
and `-V` as the first command word or anywhere in `words`: they print
`NAME VERSION` and exit 0, and the usage text gains a `-V, --version` line. An
empty `version` turns this off, and then `-V` is an ordinary unknown option.
*(ADR 1231)*

**std.args.12** — `count(name, short, help)` is a switch that may repeat
(`-vvv`, `--verbose --verbose`); `Args.count(name) int` is how many times (0
when absent) and `Args.flag` is true from 1. Details: [below](#more-on-stdargs12). *(ADR 1231)*

**std.args.13** — An unknown long option, or command, within about a third of
its length of a known name says so: `unknown option --verbos, did you mean
--verbose?`, `unknown command biuld, did you mean build?`. Details: [below](#more-on-stdargs13). *(ADR 1231)*

**std.args.14** — `completion(shell, name, specs) str ! ArgsError` and
`completion_commands(shell, name, cmds) str ! ArgsError` return a completion
script for `bash`, `zsh` or `fish`: the long and short names of the specs and,
for the second, the command names first and then each command's own options. Details: [below](#more-on-stdargs14). *(ADR 1231)*

```ail rules=std.args.12,std.args.13,std.args.14
use std.args

fn main()
    spec := [args.count("verbose", "v", "more output"), args.many("tag", "t", "a tag")]
    a := args.parse("tool", "demo", spec, ["-vv", "-t", "x", "-t", "y"]) else err
        print(err.why)
        return
    print("{a.count("verbose")} {a.all("tag")}")  # 2 ["x", "y"]
    cmds := [args.command("build", "compile it", [args.flag("release", "r", "optimise")])]
    script := args.completion_commands("fish", "tool", cmds) else err
        print(err.why)
        return
    print(script)
```

```ail rules=std.args.9,std.args.10,std.args.11
use std.args

fn main() !
    cmds := [
        args.command("add", "add a file", [args.pos("file", "what to add")]),
        args.command("list", "list files", [args.opt("sort", "s", "order", "name").from_env("TOOL_SORT")]),
    ]
    p := args.parse_commands_in("tool", "1.0", "demo", cmds, ["list"], {"TOOL_SORT": "size"})?
    print("{p.command} {p.opts.get("sort")}")
    q := args.parse_commands_in("tool", "1.0", "demo", cmds, ["add", "a.txt"], Map[str, str]())?
    print("{q.command} {q.opts.get("file")}")
    r := args.parse_commands_in("tool", "1.0", "demo", cmds, ["nope"], Map[str, str]()) else err
        print(err.why)
        return
    print(r.command)
```

```ail rules=std.args.1,std.args.2,std.args.3,std.args.4
use std.args

fn main() !
    spec := [args.flag("verbose", "v", "more output"), args.opt("out", "o", "output", "a.txt"), args.pos("input", "file")]
    a := args.parse("tool", "demo", spec, ["-v", "in.txt"])?
    print("{a.flag("verbose")} {a.get("out")} {a.get("input")}")
```

```ail rules=std.args.5,std.args.6
use std.args

fn main()
    spec := [args.opt("out", "o", "output", "a.txt"), args.pos("input", "file")]
    print(args.usage("tool", "demo", spec))
    a := args.parse("tool", "demo", spec, ["--out"]) else err
        print(err.why)
        return
    print(a.get("input"))
```

```ail rules=std.args.7,std.args.8,ct.derive.6
use std.args

struct Opts
    ## more output
    verbose bool
    ## worker count
    jobs int?
    ## file to read
    input str

impl FromArgs for Opts

fn main()
    o := Opts.parse("tool", "demo", ["-v", "-j", "4", "in.txt"]) else e
        print(e.why)
        return
    print("{o.verbose} {o.jobs} {o.input}") # true 4 in.txt
```

## Logging: `std.log`

**std.log.1** — The environment variable `LOG_LEVEL` (`debug`, `info`, `warn`,
`error` or `off`, case-insensitive; default `info`) says which messages show.
An unknown value shows nothing. *(ADR 0628)*

**std.log.2** — `use std.log` provides `debug`, `info`, `warn` and `err`, each
taking a `str`. A message at or above the level is written to standard error as
`LEVEL message` and a line break; the others are dropped. `err` is not named
`error` because that is a keyword. *(ADR 0628)*

**std.log.3** — `debug_kv`, `info_kv`, `warn_kv` and `err_kv` take a message and
a `Map[str, str]` of fields. The text line is `LEVEL message k=v k2=v2`, the
fields in the map's insertion order. *(ADR 1228)*

**std.log.4** — In the text form a field value is written bare, except that an
empty value, or one with a space, `"`, `=`, `\` or a control character, is
written as a quoted JSON string. *(ADR 1228)*

**std.log.5** — When `LOG_FORMAT` is `json` (case-insensitive), each line is one
JSON object: `level` (lower case), `msg`, then the fields, each a string, in that
order. Keys and values are JSON-escaped. *(ADR 1228)*

**std.log.6** — `log.fields(map)` gives a `Logger` that adds `map` to every line
before any per-call fields; `l.fields(more)` gives a copy that also carries
`more` (a repeated key takes the new value). A `Logger` has `debug`, `info`,
`warn`, `err`, `debug_kv`, `info_kv`, `warn_kv` and `err_kv`, filtered and
formatted as the functions above. *(ADR 1228, ADR 1357)*

**std.log.7** — `log.to_file(path) Logger ! fs.IoError` creates `path` if
needed and gives a `Logger` that appends each line to it, in either format, and
writes nothing to standard error. It fails when the file cannot be written. A
write that fails later puts a note and the line on standard error. *(ADR 1228)*

**std.log.8** — When `LOG_FILE` names a file, the functions and loggers without
a file of their own append there instead of writing to standard error. When
`LOG_TIME` is set to anything but empty or `0`, each line carries the UTC time
(`date.utc(...).iso()`), first on a text line and as `time` first in a JSON
object. Without these variables output has no time and is deterministic.
*(ADR 1228)*

**std.log.9** — When `LOG_FILE_MAX` is a positive number of bytes and a file
target is not empty, a line that would take it past that size first rotates the
file: `path.K` (`K` is `LOG_FILE_KEEP`, default 3, at least 1) is removed, each
`path.i` is renamed to `path.i+1`, and `path` is renamed to `path.1`; the line
starts a new `path`. A line longer than the limit is written whole. A rotation
that fails leaves the files as they are and the line is still written.
*(ADR 0628)*

```ail rules=std.log.1,std.log.2,std.log.3,std.log.4,std.log.6,std.log.7
use std.fs
use std.log

fn main() !
    log.debug("hidden at the default level")
    log.info("shown on standard error")
    log.info_kv("starting", {"jobs": "3", "name": "two words"})
    app := log.fields({"app": "demo"})
    app.err_kv("failed", {"code": "7"})
    sink := log.to_file("std_log_spec_example.tmp")?
    sink.info("written to the file")
    fs.remove("std_log_spec_example.tmp")?
    print("done")
```

A program can't set its own environment, so a program that shows `LOG_FORMAT`,
`LOG_FILE` or `LOG_TIME` starts `ail run` on a small child with `proc.run_with`
and sets them in `opts.env` (`std.proc.13`). The child is a temporary file; the
launcher `ail` exports `AIL_ROOT`, the directory that holds it.

```ail rules=std.log.5,std.log.8,std.log.9
use std.fs
use std.log
use std.proc

fn child(dir str, vars Map[str, str]) proc.Output ! proc.ProcError
    mut opts := proc.options()
    opts.env = vars
    opts.timeout_ms = 60000
    root := env.get("AIL_ROOT") else "."
    proc.run_with("{root}/ail", ["run", "{dir}/child.ail"], opts)?

fn main() !
    dir := fs.make_temp_dir("ail-log-spec-")?
    fs.write_text("{dir}/child.ail", "use std.log\nfn main()\n    log.info_kv(\"start\", \{\"job\": \"a b\"})\n    log.err(\"plain\")\n")?
    # std.log.5: one JSON object per line.
    json := child(dir, {"LOG_FORMAT": "json"})?
    print(json.err)
    # std.log.8: LOG_FILE sends the lines to the file and nothing to standard error.
    file := "{dir}/out.log"
    quiet := child(dir, {"LOG_FILE": file})?
    print(quiet.err.is_empty())
    print(fs.read_text(file)?)
    # std.log.8: LOG_TIME puts a UTC time first on a text line.
    stamped := child(dir, {"LOG_TIME": "1"})?
    print(stamped.err.starts_with("20") and stamped.err.contains(" INFO start job=\"a b\""))
    fs.remove(file)?
    # std.log.9: LOG_FILE_MAX rotates by size and LOG_FILE_KEEP bounds the old files.
    child(dir, {"LOG_FILE": file, "LOG_FILE_MAX": "40", "LOG_FILE_KEEP": "1"})?
    child(dir, {"LOG_FILE": file, "LOG_FILE_MAX": "40", "LOG_FILE_KEEP": "1"})?
    print(fs.exists("{file}.1") and not fs.exists("{file}.2"))
    fs.remove("{file}.1")?
    fs.remove(file)?
    fs.remove("{dir}/child.ail")?
    fs.remove(dir)?
```

## Windows: `std.ui`

A window showing a grid of monospace text cells, with keyboard and resize
events: enough for a text editor or a dashboard. Colors are `int`s
`0xRRGGBB`; only the low 24 bits count. *(ADR 0177)*

```ail skip=context
struct Window              # a handle; at most one window is open
struct Size
    cols int
    rows int
struct Modifiers
    ctrl bool
    alt bool
    shift bool
enum Event
    Key(key KeyCode, ctrl bool, alt bool, shift bool)
    Resize(cols int, rows int)
    Close
    Mouse(col int, row int, button MouseButton, kind MouseKind)
    Scroll(lines int)
enum KeyCode
    Text(text str)
    Enter
    Tab
    Backspace
    Delete
    Insert
    Escape
    Up
    Down
    Left
    Right
    Home
    End
    PageUp
    PageDown
    F(n int)
enum MouseButton
    Left
    Middle
    Right
enum MouseKind
    Down
    Up
    Drag
error struct UiError
    kind UiKind
    message str
enum UiKind
    NoDisplay
    Closed
    Other
```

**std.ui.1** — `open(title str, cols int, rows int) Window ! UiError` opens
a window `cols` by `rows` cells in size, with every cell blank (a space,
light grey on black). It fails with `kind` `NoDisplay` when no window can
be shown (no display, or a run without a window host), and `Other` when
`cols` or `rows` is outside 1 to 1000 or a window is already open. In a native build the window is drawn by the
`std.app` host (`std.app.10`) as one canvas of the cell grid: `NoDisplay` when
the host can't start, `click` is a `down` mouse event (no `up` or `drag` yet),
and the clipboard is the program's own. *(ADR 0177, ADR 0863, ADR 1068)*

**std.ui.2** — The methods of `Window` are `size`, `clear`, `put`, `cursor`,
`present`, `next_event`, `poll_event`, `modifiers`, `set_title` and `close`; naming another is a
compile-time error. All but `size(self) Size` and `modifiers(self) Modifiers`
take `mut self`. `size` is the
grid's size in cells, which follows `Resize` events; it is 0 by 0 for a
window that was never opened or has been closed with `close`. *(ADR 0177)*

**std.ui.3** — `clear(mut self, bg int)` makes every cell a space on `bg`.
*(ADR 0177)*

**std.ui.4** — `put(mut self, col int, row int, text str, fg int, bg int)`
writes `text` into the cells from (`col`, `row`) rightwards, one character
per cell; columns and rows count from 0 at the top left. What falls outside
the grid on any side is dropped, so any `col` and `row` are allowed. A
character outside printable Latin-1 (U+0020–U+007E, U+00A0–U+00FF),
including a tab, shows as `?`. *(ADR 0177)*

**std.ui.5** — Drawing is buffered: `clear` and `put` change only the grid,
and `present(mut self)` shows it. `cursor(mut self, col int, row int)` sets
where the caret, a thin bar in white or black, whichever shows on the cell's
background, is drawn at the next `present`; a position outside the grid,
such as (-1, -1), hides it. *(ADR 0177)*

**std.ui.6** — `next_event(mut self) Event` waits for the next event;
`poll_event(mut self) Event?` returns `none` at once if there is none.
`Resize` reports a new size in cells, and the grid has that size before the
event is returned: cells that still fit are kept, new cells are blank.
`Close` means the window was closed (std.ui.8). *(ADR 0177)*

**std.ui.7** — In `Key(key, ctrl, alt, shift)`, `key` is a `KeyCode`:
either `Text(text)`, the typed character (`"a"`, `"A"`, `" "`, `"é"`,
following the keyboard layout and Shift), or a named key `Enter`, `Tab`,
`Backspace`, `Delete`, `Insert`, `Escape`, `Up`, `Down`, `Left`, `Right`,
`Home`, `End`, `PageUp`, `PageDown` or `F(n)` for `n` from 1 to 12. While
Ctrl is held, a text key gives its unshifted character (Ctrl-S is
`Key(Text("s"), true, false, false)`, Ctrl-Shift-S has `shift` true), and no
typed character is reported. On macOS, Command reports as `ctrl`. Modifier
keys alone give no event. `key.name()` is the key's text or its name in lower
case (`enter`, `pageup`, `f5`); `key.text()` is the text, or `none` for a
named key; `key_code(name)` is the inverse of `name()`. *(ADR 0177,
ADR 1068)*

**std.ui.8** — When the user closes the window, the next event is `Close`.
After that, and after `close(mut self)`, the window is closed: `next_event`
and `poll_event` return `Close`, and drawing does nothing. A program that
ends closes its window. *(ADR 0177)*

**std.ui.9** — `ui.open`, `ui.clipboard_get`, `ui.clipboard_set` and every
`Window` method give the capability `ui`
and the effect `io` (`eff.infer.4`), so `ail run --deny ui` refuses a program
that can open a window (`eff.cap.1`). *(ADR 0177)*

```ail norun rules=std.ui.1,std.ui.2,std.ui.5,std.ui.6,std.ui.7,std.ui.8
use std.ui

fn main()
    mut w := ui.open("Hello", 40, 5) else err
        print("no window: {err.kind}")
        return
    while true
        w.clear(0x202020)
        w.put(1, 1, "Hello, AIL (Esc quits)", 0xFFFFFF, 0x202020)
        w.present()
        match w.next_event()
            Key(key, _, _, _) =>
                if key == Escape
                    break
            Resize(_, _) | Mouse(_, _, _, _) | Scroll(_) => continue
            Close => break
    w.close()
```

**std.ui.10** — `Mouse(col, row, button, kind)` reports a mouse button over
cell (`col`, `row`): `button` is a `MouseButton` (`Left`, `Right` or
`Middle`), and `kind` is a `MouseKind`: `Down` when it is pressed, `Up` when
it is released, and `Drag` when the mouse moves to another cell while it is
held. Movement with no button held gives no event. *(ADR 0240, ADR 1068)*

**std.ui.11** — `Scroll(lines)` reports the wheel or a trackpad: `lines` is
the number of text lines to scroll, positive towards the end of a document.
A wheel notch is about 3 lines. *(ADR 0240)*

**std.ui.12** — `clipboard_set(text str)` puts `text` on the clipboard, and
`clipboard_get() str?` returns its text, or `none` when it holds no text.
Under `ail run` this is the system clipboard where the platform's tools
reach it (`pbcopy` on macOS, `wl-copy`, `xclip` or `xsel` on Linux,
PowerShell on Windows); otherwise, and always under `ail test`, it is a
clipboard of the program's own, so tests never read or change the user's.
Neither needs an open window. *(ADR 0240)*

**std.ui.13** — `set_title(mut self, text str)` changes the window's title;
on a closed window it does nothing. *(ADR 0240)*

**std.ui.14** — `modifiers(self) Modifiers` returns which of Ctrl, Alt and
Shift were held when the last event that `next_event` or `poll_event`
returned happened (as std.ui.7 reports them, Command counting as Ctrl on
macOS), so a program can tell a Shift-click from a click. Before any event,
and on a closed window, all three are false. *(ADR 0242)*

**std.ui.15** — `set_font_size(mut self, px int)` changes the font to the
available size nearest `px` (the smaller on a tie); `font_size(self) int`
returns it. A size is a cell height in pixels, one of 10, 12, 13, 14, 15,
18, 20, 24, 26, 28, 30, 36 and 40; a window opens at 20. The window keeps
its size in pixels, so when the number of cells that fit changes, a
`Resize` event follows (std.ui.7) and the grid takes the new size when the
program receives it. On a window that is not open, `set_font_size` does
nothing visible. *(ADR 0243)*

**std.ui.16** — `put_styled(mut self, col int, row int, text str, fg int,
bg int, style Style)` is `put` (std.ui.4) with a `ui.Style(bold, italic,
underline)` drawn into each cell; `put` draws plain text. The backend
synthesises the styles from the one font: bold thickens strokes, italic
slants them, underline marks the row below the baseline. *(ADR 0294)*

**std.ui.17** — `ui.BLACK`, `BLUE`, `CYAN`, `GRAY`, `GREEN`, `MAGENTA`,
`ORANGE`, `RED`, `WHITE` and `YELLOW` are `int` colors (0xRRGGBB) usable
wherever a color is. Any other `ui.NAME` that isn't a function or type is
an error naming the colors. *(ADR 0294)*

**std.ui.18** — `set_cursor(mut self, col int, row int, shape Cursor)`
places the caret like `cursor` (std.ui.5) and sets its shape: `Bar` (a
thin line at the cell's left, `cursor`'s shape), `Block` (the cell's colors
swapped) or `Underline` (a line at the cell's foot). *(ADR 0294)*

### Widgets: `std.ui.widgets`

**std.ui.19** — `use std.ui.widgets` imports a standard module written in
AIL and shipped inside the toolchain. It is an ordinary module (spec 16):
its items are used qualified (`widgets.ListView`), its source is shown as
`<std>/ui/widgets.ail` in diagnostics, and it needs the `ui` capability
only where it draws. It is the one standard module with a submodule path.
*(ADR 0314)*

**std.ui.20** — A widget's colors come from a theme, a `Map[str, int]` keyed
by the kinds the editor's themes use (`bg`, `fg`, `pane_bg`, `line_bg`,
`select_bg`, `status_bg`, `status_fg`, `gutter_fg`); `widgets.color(theme,
kind)` gives a kind's color, with the dark default for a kind the theme
leaves out. *(ADR 0315)*

**std.ui.21** — Every widget has `render(self, r Rect, theme) List[Run]`,
which is pure and fills exactly the cells of `r`; `draw(self, mut w, r,
theme)`, which puts those runs on a window; and `on_event(mut self, ev
ui.Event, ...) Action`, where `Action` is `Ignored` (not for this widget),
`Changed`, `Submit` (Enter, a press, or a click on a choice) or `Cancel`
(Escape). Widgets that take mouse events also take their `Rect`.
`widgets.text_rows(runs, cols, rows)` gives the text a window would show,
so a program can print or test a screen without one. *(ADR 0315)*

**std.ui.22** — `ListView` shows the items that `widgets.fuzzy` keeps for
its `filter`: those holding the filter's characters in order, ignoring
case. Typing edits the filter; Up, Down, PageUp and PageDown move the
selection, which stays visible; `chosen()` is the selected item. With no
match it shows its `empty` text. *(ADR 0315)*

**std.ui.23** — `TextField` edits one line: printable keys insert at the
cursor, and Backspace, Delete, Left, Right, Home and End do what they
name. `caret_col(r)` is the caret's column, and `draw` places the caret
there. *(ADR 0315)*

**std.ui.24** — `Button` is pressed by a click, or by Enter or Space while
`focused`. `Dialog` shows a message above its choices; Left, Right and Tab
move between them. `Pane` scrolls lines with a cursor line (a `cursor`
outside the lines highlights none) and takes the wheel. `Tree` shows
`Node`s in depth-first order, hiding the children of a closed node; Right
opens, Left closes, Enter opens or closes a parent and submits a leaf.
*(ADR 0315)*

**std.ui.25** — Layout is pure arithmetic on `Rect`. `left(n)` and `top(n)`
keep the first `n` columns or rows, clamped to the rectangle; `inset(n)`
shrinks every side by `n`, never below zero; `has(c, r)` tests a cell.
`cols_of(sizes)` and `rows_of(sizes)` split a rectangle side by side or
stacked: a size of 0 or more is fixed, and -1 shares what is left evenly,
the first such sizes taking any remainder. *(ADR 0973)*

**std.ui.26** — `Label` shows its `text` (bold if `bold`) cut or padded to
its rectangle. It takes no events. *(ADR 0973)*

**std.ui.27** — `Checkbox` toggles `checked` on a click, or on Space or
Enter while `focused`, and answers `Changed`. `RadioGroup` shows one choice
per row; Up and Down move `selected`, a click on a row picks it (both
`Changed`), Enter answers `Submit`, and `chosen()` is the selected choice.
*(ADR 0973)*

**std.ui.28** — `ProgressBar` shows `done` of `total` as a bar and a
percentage (`percent()`, 0 to 100; an empty total is 0). `Tabs` shows one
row of titles; Left, Right and Tab move `selected`, and a click on a title
picks it (all `Changed`). *(ADR 0973)*

**std.ui.29** — `widgets.draw_runs(mut w, runs)` puts each `Run` on window `w`
(`w.put`, or `w.put_styled` with bold when the run is bold), in order. It is what
every widget's `draw` does with its `render` (`std.ui.21`), for a program that
composes several widgets' runs itself. *(ADR 0315)*

```ail norun rules=std.ui.29
use std.ui
use std.ui.widgets

fn main() !
    mut w := ui.open("runs", 20, 2)?
    runs := [
        widgets.Run(col: 0, row: 0, text: "hello", fg: 0xeeeeee, bg: 0x101010, bold: true),
        widgets.Run(col: 0, row: 1, text: "world", fg: 0xeeeeee, bg: 0x101010, bold: false),
    ]
    w.clear(0x101010)
    widgets.draw_runs(mut w, runs)
    w.present()
    w.close()
```

**std.ui.30** — Three widget helpers that a program calls between events.
`ListView.scroll_to(rows)` moves `top` the least that keeps `selected` within
`rows` shown rows. `Pane.to_end(rows)` puts the cursor on the last line (0 for
no lines) and `top` so that the last `rows` lines show (never below 0).
`Tree.has_children(i)` is true when node `i` is followed by a deeper node;
`Tree.visible()` uses it to hide what a closed node holds. *(ADR 0315)*

```ail rules=std.ui.30
use std.ui.widgets

fn main()
    mut l := widgets.ListView.new(["a", "b", "c", "d", "e"])
    l.selected = 4
    l.scroll_to(2)
    assert_eq(l.top, 3)
    l.selected = 1
    l.scroll_to(2)
    assert_eq(l.top, 1)
    mut p := widgets.Pane.new(["one", "two", "three", "four", "five"])
    p.to_end(2)
    assert_eq(p.cursor, 4)
    assert_eq(p.top, 3)
    p.to_end(10)
    assert_eq(p.top, 0)
    tr := widgets.Tree.new([
        widgets.Node(label: "a", depth: 0, open: true),
        widgets.Node(label: "b", depth: 1, open: false),
        widgets.Node(label: "bc", depth: 2, open: false),
        widgets.Node(label: "c", depth: 0, open: false),
        widgets.Node(label: "d", depth: 1, open: false),
    ])
    assert(tr.has_children(0))
    assert(tr.has_children(1))
    assert(not tr.has_children(2))
    assert(tr.has_children(3))
    assert(not tr.has_children(4))
    assert_eq(tr.visible(), [0, 1, 3])
```

## Tensors: `std.tensor`

Dense arrays of numbers whose operations run as whole-array kernels: on the
CPU's vector unit and, for large products, on several cores. This is the
CPU slice of ADR 0247; device backends are allowed by ADR 0381 and not
yet implemented. *(ADR 0328)*

**std.tensor.1** — `tensor.Tensor[T]` is a value (ADRs 0060–0063) holding
a shape and `int` or `float` elements, row-major. It has no fields and no
struct literal; it is built by std.tensor.2 and read by its methods, none
of which changes the receiver. Its functions and methods have no effects
(`eff.infer.4`). A tensor of any other element type is a compile-time
error. *(ADR 0328)*

**std.tensor.2** — `tensor.from(xs List[T])` is the 1-D tensor of `xs`;
`tensor.from(xs List[T], shape List[int])` gives it `shape`.
`tensor.zeros(shape List[int])` is all zeros, `Tensor[float]` unless the
expected type is `Tensor[int]`. A negative size, or a shape whose element
count differs from `xs.len()`, traps. *(ADR 0328)*

**std.tensor.3** — The methods are `add`, `dot`, `len`, `map`, `matmul`,
`max`, `mean`, `mul`, `reshape`, `shape`, `sum`, `to_list` and `transpose`
(ADR 0345). `shape() List[int]`,
`len() int` (the element count), `to_list() List[T]` (row-major), and
`reshape(shape List[int]) Tensor[T]` (the same elements; traps like
std.tensor.2 when the count differs). Any other method is a compile-time
error that lists them. *(ADR 0328)*

**std.tensor.4** — `a.add(b)` and `a.mul(b)` are elementwise `+` and `*`;
`a.dot(b) T` is the sum of the elementwise products. `a` and `b` have the
same element type (checked). `add`, `mul` and the operators broadcast
NumPy-style (std.tensor.10): the shapes line up from the right, and per axis
the sizes are equal or one is 1, which stretches to the other; a missing
leading axis counts as 1. The result has the broadcast shape. `dot` needs
equal shapes. Shapes that don't broadcast trap. *(ADR 0328, amended by ADR 0522)*

**std.tensor.5** — On `float` tensors, `add`, `mul` and `/` round each element
as `+`, `*` and `/` do. `sum` and `dot` add in this order: element `i` (or
product `i`) goes to partial sum `i % 16` for the first `16 * (n / 16)`
elements; the partial sums then halve, `s[i] += s[i + h]` for `h` = 8, 4,
2, 1; the remaining elements are added to `s[0]` in order. Products are
rounded before they are added (no fused multiply-add). So a result is the
same on every target and vector unit (ADR 0008), though it can differ in
the last bits from a plain loop that adds left to right. *(ADR 0329)*

**std.tensor.6** — On `int` tensors, `sum`, `dot` and `matmul` add in
index order and trap when a product or a running sum doesn't fit `int`;
`add` and `mul` trap when an element's result doesn't fit. *(ADR 0329)*

**std.tensor.7** — `a.matmul(b) Tensor[T]` multiplies an `m` by `k` tensor
by a `k` by `n` one. Element `(i, j)` adds `a(i, p) * b(p, j)` for `p` from
0 to `k - 1`, in that order, starting from zero: exactly the plain triple
loop. Tensors that aren't both 2-D, or whose inner sizes differ, trap. When
`m * k * n` is at least 64³ the rows are split across the thread pool
(`conc.par.9`); the result doesn't change. With one column in `b` every element is one chain of adds, so the
speed is the add latency: use `a.dot(v)` for a single vector (ADR 1399). *(ADR 0329)*

**std.tensor.8** — `t.map(|x| e)` evaluates `e` once per element, in
row-major order, with `x` bound to the element, and gives a tensor of the
same shape. `e` is `int` or `float` and decides the new element type.
*(ADR 0328)*

**std.tensor.9** — Two tensors are `==` when their shapes and their
elements are equal. A tensor's text form is the call that rebuilds it:
`tensor.from([1.0, 2.0])`, with the shape after the list when the tensor
isn't 1-D. *(ADR 0328)*

**std.tensor.10** — `a + b`, `a - b`, `a * b` and `a / b` with a tensor
operand are elementwise, with no other arithmetic operator defined for
tensors. Both operands are tensors with one element type and broadcastable
shapes (std.tensor.4; `a + b` is `a.add(b)`, `a * b` is `a.mul(b)`), or one
is a tensor and the
other a scalar of its element type, on either side, which is taken with
every element: `t * 2.0`, `1.0 - t`, `8.0 / t`. `/` is defined on `float`
tensors only; `/` on a `Tensor[int]` is a compile-time error. An `int`
literal beside a `Tensor[float]` is a `float` (`type.num.10`). Rounding is
std.tensor.5's and overflow std.tensor.6's; other operand types are a
compile-time error, and shapes that don't broadcast trap. `+=`, `-=` and `*=` follow.
Matrix product stays `a.matmul(b)`. *(ADR 0344, ADR 0507)*

**std.tensor.11** — `t.sum()`, `t.max()` and `t.mean()` reduce every element
to a `T`; `t.sum(axis int)`, `t.max(axis)` and `t.mean(axis)` reduce along
one axis to a `Tensor[T]` whose shape drops that axis. Each result adds its
elements, taken along the axis in index order, in std.tensor.5's order, so
the axis sum of a row equals `sum()` of that row bit for bit; `int` sums are
std.tensor.6's. `max` keeps the first element and replaces it by each later
one that is `>` it: a NaN never replaces it, and ties keep the earlier one.
`mean` is the sum divided by the count, and is a compile-time error on
`Tensor[int]`. An axis outside `0` to rank − 1 traps, and so do `max` and
`mean` of zero elements. *(ADR 0345)*

**std.tensor.12** — `t.transpose()` of an `m` by `n` tensor is the `n` by
`m` tensor whose element `(j, i)` is `t`'s `(i, j)`. A tensor that isn't
2-D traps. *(ADR 0345)*

**std.tensor.13** — `t.relu()`, `t.sigmoid()` and `t.tanh()` apply an
activation to each element of a `float` tensor and give a tensor of the
same shape. `relu(x)` is `x` when `x > 0.0` and `0.0` otherwise, except
that a NaN stays NaN. `sigmoid(x)` is `1.0 / (1.0 + exp(-x))` and `tanh` is
the hyperbolic tangent, both with the platform's `exp` and `tanh`, so their
last bit may differ between operating systems. Each element is computed by
the same scalar code on every ISA, so std.tensor.5's vector paths don't
apply to them.
These methods on a `Tensor[int]` are a compile-time error. *(ADR 0507)*

**std.tensor.14** — `-t` on a tensor negates each element and gives a tensor
of the same shape and element type. A `float` is negated exactly, so `-0.0`
is a result. An `int` element that is the least `int` traps as in
std.tensor.6. *(ADR 0508)*

**std.tensor.15** — `t[i]` (an `int` `i`) is the tensor of `t`'s rows after
the first, with that first axis dropped: a 1-D tensor's `t[i]` has shape
`[]`. `t[lo..hi]` and `t[lo..=hi]` (a missing bound is the start or the end)
are the rows of that range, with every axis kept. The index is typed as a
`tensor.Tensor[T]` in both cases, so the checker doesn't need a rank. A
row index outside `0` to the row count, or a range outside it, traps. An
index that is not an `int` is a compile-time error. `t.item()` is the one
element of a tensor with exactly one element and traps otherwise. Assigning
to an element, `t[i] = v`, is a compile-time error: a tensor is a value, so
build a new one. *(ADR 0509)*

**std.tensor.16** — `t.conv2d(k)` is the valid 2-D convolution of an `h` by
`w` `float` image `t` with an `kh` by `kw` kernel `k`, stride 1 and no
padding: the result is `(h - kh + 1)` by `(w - kw + 1)`. Each output adds
its products in the kernel's row-major order, one at a time, so the sum is
the same on every target. Both operands must be 2-D, and the kernel must
fit the image; otherwise the call traps. `conv2d` on a `Tensor[int]` is a
compile-time error. *(ADR 0521)*

**std.tensor.17** — `t.argmax(axis)` and `t.argmin(axis)` give the `int`
index of the largest or smallest element along `axis`, as a `Tensor[int]`
whose shape drops that axis; with no argument they give the index in the
flattened tensor, an `int`. The first of equal elements wins, and a NaN never
replaces the running best, as `max` does (std.tensor.11). An empty axis
traps. *(ADR 0523)*

**std.tensor.18** — `t.clamp(lo, hi)` on a `float` tensor limits each element
to `[lo, hi]`; a NaN stays NaN. Bounds that are NaN, or with `lo > hi`, trap.
On a `Tensor[int]` it is a compile-time error. *(ADR 0523)*

**std.tensor.19** — `t.round()` on a `float` tensor rounds each element half
away from zero to an `int`, giving a `Tensor[int]` of the same shape. A NaN,
an infinity or a value outside `int` traps. On a `Tensor[int]` it is a
compile-time error. *(ADR 0523)*

**std.tensor.20** — A chain of two or more elementwise operations on tensors
(`+ - * /`, unary `-`, and `relu()`, `sigmoid()`, `tanh()` with no arguments)
over names and float literals may run as one pass over the elements. The
result is the same as the unfused calls, element by element, including traps
and NaN, and the tree walker and the bytecode tier agree. A chain over
`f32` tensors runs the same operations at `f32` (std.tensor.21). A chain whose
inputs don't share one shape, or that has an `int` input, runs unfused.
Fusion is not visible in the program. *(ADR 0524)*

```ail rules=std.tensor.20
fn main()
    a := tensor.from([1.0, -2.0, 3.0, 0.5], [2, 2])
    b := tensor.from([4.0, 8.0, -1.0, 2.0], [2, 2])
    print((a * b + a).relu())     # tensor.from([5.0, 0.0, 0.0, 1.5], [2, 2])
    print(-(a - b) / b)           # tensor.from([0.75, 1.25, 4.0, 0.75], [2, 2])
    print((a * 2.0 - b).sigmoid().tanh().sum() > 0.0)   # true
```

**std.tensor.24** — `t.softmax()` on a `float` or `f32` tensor of at least one
axis gives a tensor of the same shape in which each row along the last axis is
`exp(x - m)` divided by the sum of the row's `exp(x - m)`, where `m` is the
row's largest element. The sum runs in element order. A row that holds a NaN
or an infinity gives NaN for that row. An empty last axis traps. An `f32`
tensor is computed in `float` and rounded once, as std.tensor.21 does for the
other activations. On a `Tensor[int]` it is a compile-time error. Fusion
(std.tensor.20) does not cover it. *(ADR 0827)*

```ail rules=std.tensor.24
fn main()
    print(tensor.from([0.0, 0.0]).softmax())    # tensor.from([0.5, 0.5])
    a := tensor.from([1.0, 3.0, 2.0, 2.0, 2.0, 2.0], [2, 3])
    print(a.softmax().map(|x| x * 100.0).round())   # per row: 9 67 24, then 33 33 33
```

**std.tensor.25** — `tensor.from_fn(shape, |i| e)` builds a tensor whose element
at flat (row-major) index `i` is `e`, computed in index order. `shape` is an
`int` (a 1-D tensor of that length) or a `List[int]` as in `tensor.zeros`; a
negative size or too many elements traps with std.tensor.2. The function takes
the `int` index and gives an `int`, a `float` or an `f32`, and that is the
element type. A call with another argument count, a function that is not
written `|i| e`, a shape of another type, or a function that gives another type
is a compile-time error. *(ADR 0831)*

```ail rules=std.tensor.25
fn main()
    print(tensor.from_fn(4, |i| i.to_float() * 0.5))   # tensor.from([0.0, 0.5, 1.0, 1.5])
    print(tensor.from_fn([2, 3], |i| i * i))           # tensor.from([0, 1, 4, 9, 16, 25], [2, 3])
```

**std.tensor.21** — `tensor.Tensor[f32]` holds `f32` elements (ADR 0796). It has
the methods and operators of `Tensor[float]`, and each result is rounded to
`f32` once: the operations are single-precision IEEE operations, and `sum`,
`dot`, `max`, `mean` and `matmul` accumulate in `f32` in the order of
std.tensor.5, on every path. A `float` scalar in an expression is rounded to
`f32` at the boundary. `tensor.from(xs, shape)` and `tensor.zeros(shape)` build
a `Tensor[f32]` when the expected type is one; `xs` is a `List[float]`, rounded
element by element. A `Tensor[f32]` and a `Tensor[float]` in one expression are
a compile-time error. `to_list()` gives a `List[float]`. *(ADR 0796, ADR 0797)*

**std.tensor.22** — `t.to_f32()` rounds each element of a `Tensor[float]` to
`f32`, and `t.to_float()` widens each element of a `Tensor[f32]` exactly to
`float`. Either on the other element type, or on an `int` tensor, is a
compile-time error. *(ADR 0798)*

```ail rules=std.tensor.21,std.tensor.22
fn half() tensor.Tensor[f32]
    tensor.from([1.0, 2.0, 3.0, 4.0], [2, 2])

fn main()
    a := half()
    print(a * 2.0 + a)             # tensor.from([3.0, 6.0, 9.0, 12.0], [2, 2]).to_f32()
    print(a.to_list())             # [1.0, 2.0, 3.0, 4.0]
    print(a.to_float().sum())      # 10.0
    print(a.map(|x| x * x).sum())  # 30.0
```

**std.tensor.26** — `tensor.from_f32_le(b, shape)` is a `Tensor[f32]` of the given shape whose elements are the
little-endian `f32` numbers of the `bytes` `b`, in row-major order: element `i` is `b.f32_le(4 * i)`. `b` must hold
exactly four bytes for every element of `shape`, and `shape` follows std.tensor.2 (no negative size, no more than
2^40 elements); otherwise the call traps, naming the length that was given. On native targets the data is copied
once, with no `List[float]` in between, so a row block of weights stored as `f32` in a mapped file
(`fs.map`) becomes a tensor without the 8-byte round trip of `tensor.from(b.f32s_le(0, n), shape).to_f32()`. The
elements are the stored bit patterns, so a NaN keeps its payload. Experimental in 0.3
([ADR 1305](../decisions/1305-experimental-std-modules.md)). *(ADR 1399)*

```ail rules=std.tensor.26
fn main()
    mut raw := List[u8]()
    for x in [1.5, -2.0, 0.25, 4.0]
        raw.push_f32_le(x)
    t := tensor.from_f32_le(bytes.from_list(raw), [2, 2])
    print(t.sum())          # 3.75
    print(t.matmul(t))      # tensor.from([1.75, -11.0, 1.375, 15.5], [2, 2]).to_f32()
```

**std.tensor.27** — `tensor.from_f32(xs, shape)` is a `Tensor[f32]` of the given shape whose elements are those of the
`List[f32]` `xs`, in row-major order. The shape follows std.tensor.2 (no negative size, no more than 2^40 elements, and
as many elements as `xs`); otherwise the call traps with its messages. On native targets the elements are narrowed into
the packed data in one pass, with no `List[float]` and no second `to_f32` copy in between. Experimental in 0.3
([ADR 1305](../decisions/1305-experimental-std-modules.md)). *(ADR 1399)*

```ail rules=std.tensor.27
fn main()
    mut xs := List[f32]()
    for x in [1.5, -2.0, 0.25, 4.0]
        xs.push(x.to_f32())
    t := tensor.from_f32(xs, [2, 2])
    print(t.sum())          # 3.75
```

**std.tensor.28** — *(experimental)* `w.matmul_q(kind, m, x)` on `bytes` multiplies `m` rows of quantized weights by the
`k` by `n` `Tensor[f32]` `x` and gives an `m` by `n` `Tensor[f32]`. `kind` is `"q4_k"`, `"q6_k"`, `"q8_0"`, `"f16"` or
`"bf16"`; `w` holds `m` rows of `k / 256` super-blocks (Q4_K, 144 bytes; Q6_K, 210 bytes) or `k / 32` blocks (Q8_0, 34 bytes)
in the layouts of `type.bytes.30`, or `k` little-endian half-precision or bfloat16 numbers (`k` a multiple of 16), each
weight its number widened exactly to `f32`. Weight `(i, p)` is dequantised in `f32`, each product and difference rounded to `f32`: Q4_K
`d * sc * q - dmin * mn` (`d1 = d * sc` and `m1 = dmin * mn` rounded first, as GGUF's reference), Q6_K `(d * scale) * (q - 32)`,
Q8_0 `d * q`, `d` and `dmin` the half-precision numbers of the block read as `f32`. Element `(i, j)` of the result adds
`dq(w(i, p)) * x(p, j)` for `p` from 0 to `k - 1`, in that order, starting from zero, as `f32` operations, unfused: the
order and rounding of std.tensor.7, so the result is the same on every target. The call traps (naming the sizes) for another
`kind`, a negative `m`, an `x` that is not 2-D, a `k` that is not a multiple of the block size, or a `w` whose length is not
exactly `m * (k / block) * block bytes`. It runs on the calling thread; split the rows of `w` to use several. Rows are
dequantised a few at a time (vector kernels on x86-64 and ARM64) into a buffer of at most `16 k` elements, so no copy of
all the weights is made; with 8 or fewer columns 16 rows share each vector of sums. It differs from `rows_q4_k` and
its kin (`type.bytes.33`), which multiply by activations quantised to `i8` in integer sums. A receiver written as a slice
of a variable or a field (`w[a..b].matmul_q(...)`) is read in place, its bounds checked and trapped as a slice's
(`type.bytes.4`), so a model's rows in a mapped file are not copied. Native only. *(ADR 1498, ADR 1547)*

```ail rules=std.tensor.28
fn main()
    mut q := List[u8]()
    q.push_f16_le(0.5)                      # d
    for l in 0..32
        q.push((l + 240).bit_and(255).to_u8())  # digits -16 to 15
    x := tensor.from([1.0 for _i in 0..32], [32, 1]).to_f32()
    print(bytes.from_list(q).matmul_q("q8_0", 1, x))   # tensor.from([-8.0], [1, 1]).to_f32()
```

**std.tensor.23** — `t.top2(axis)` on a `float` or `f32` tensor gives three
tensors of the shape without `axis`: the index of each row's best element, the
index of its second-best, and the margin (best minus second) in `t`'s element
type. The best is the first largest element, and a tie with it is the second,
so its margin is `0`; a NaN never replaces either. A NaN best, or a row without
a second value, traps. An `int` tensor is a compile-time error, and an `axis`
with fewer than two elements traps. *(ADR 0813)*

```ail rules=std.tensor.23
fn main()
    s := tensor.from([0.1, 0.9, 0.4, 0.7, 0.7, 0.3], [2, 3])
    best, second, margin := s.top2(1)
    print(best)      # tensor.from([1, 0])
    print(second)    # tensor.from([2, 1])
    print(margin)    # the margins 0.5 and 0.0, up to rounding
```

```ail rules=std.tensor.1,std.tensor.2,std.tensor.3,std.tensor.4,std.tensor.5,std.tensor.7,std.tensor.8,std.tensor.9,std.tensor.10,std.tensor.11,std.tensor.12,std.tensor.13,std.tensor.14
fn main()
    a := tensor.from([1.0, 2.0, 3.0, 4.0], [2, 2])
    print(a * 2.0 - a)        # tensor.from([1.0, 2.0, 3.0, 4.0], [2, 2])
    print(a.sum(0))           # tensor.from([4.0, 6.0])
    print(a.transpose().max(1))   # tensor.from([3.0, 4.0])
    print(a.matmul(a))        # tensor.from([7.0, 10.0, 15.0, 22.0], [2, 2])
    print(a.map(|x| x * 2.0).sum())   # 20.0
    print(tensor.from([1, 2, 3]).dot(tensor.from([4, 5, 6])))   # 32
```

```ail rules=std.tensor.15,std.tensor.16,std.tensor.17,std.tensor.18,std.tensor.19
fn main()
    a := tensor.from([1.0, 2.0, 3.0, 4.0, 5.0, 6.0], [3, 2])
    print(a[1])                    # tensor.from([3.0, 4.0])
    print(a[0..2].sum())           # 10.0
    print(a + tensor.from([10.0, 20.0]))   # broadcast over the last axis
    img := tensor.from([1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0], [3, 3])
    print(img.conv2d(tensor.from([1.0, 0.0, 0.0, -1.0], [2, 2])))
    scores := tensor.from([0.1, 0.9, 0.4, 0.7, 0.2, 0.3], [2, 3])
    print(scores.argmax(1))        # tensor.from([1, 0])
    print(tensor.from([-1.5, 0.5, 2.5]).clamp(0.0, 1.0))
    print(tensor.from([2.5, -2.5, 0.49]).round())
```

## Examples

Conformance examples (ADR 0002) for the rules above. File examples run in a
scratch directory and remove what they make. `norun` examples are checked
but not run: they need a window, a network, or a clipboard the harness
doesn't have.

```ail rules=std.use.1,std.use.2
use std.path as pth
use std.env

fn main()
    print(pth.ext("notes.txt"))       # txt: `as` names the module
    print(env.args().len())           # qualified function access
```

```ail error=std.use.3
use std.io
use std.fs as io                      # error: `io` is already the name of a module
```

```ail rules=std.use.3
use std.fs
use std.path as path_mod

fn main()
    print(fs.exists("no-such-file-here"))
    print(path_mod.base("a/b.txt"))   # b.txt
```

```ail rules=std.fs.1,std.fs.2,std.fs.3,std.fs.4
use std.fs

fn main() !
    fs.write_text("fs_a.txt", "one\n")?
    fs.append_text("fs_a.txt", "two\n")?
    print(fs.read_text("fs_a.txt")?)  # one, two
    print(fs.exists("fs_a.txt"))      # true
    fs.remove("fs_a.txt")?
    print(fs.exists("fs_a.txt"))      # false
```

```ail rules=std.fs.1
use std.fs

fn main()
    text := fs.read_text(".") else err
        print("{err.kind}")          # is_dir
        ""
    print(text.len())                # 0
```

```ail rules=std.fs.5,std.fs.6,std.fs.7
use std.fs

fn main() !
    fs.make_dir("fs_b/a/b")?         # creates the missing parents
    fs.make_dir("fs_b/a/b")?         # an existing directory is not a failure
    fs.write_text("fs_b/z.txt", "")?
    fs.write_text("fs_b/a.txt", "")?
    print(fs.list_dir("fs_b")?)      # [a, a.txt, z.txt]: sorted by bytes
    fs.remove("fs_b") else err
        print(err.kind)              # not_empty: nothing removes a tree
    fs.remove("fs_b/a/b")?
    fs.remove("fs_b/a")?
    fs.remove("fs_b/a.txt")?
    fs.remove("fs_b/z.txt")?
    fs.remove("fs_b")?
```

```ail rules=std.fs.8,std.fs.9
use std.fs

fn main() !
    fs.make_dir("fs_c/sub")?
    fs.write_text("fs_c/b.ail", "")?
    fs.write_text("fs_c/sub/a.ail", "")?
    fs.write_text("fs_c/.hidden", "")?
    print(fs.walk("fs_c")?)          # the files below fs_c, dot names included
    print(fs.glob("fs_c/*.ail"))     # [fs_c/b.ail]
    print(fs.glob("fs_c/**/*.ail"))  # [fs_c/b.ail, fs_c/sub/a.ail]
    fs.remove("fs_c/sub/a.ail")?
    fs.remove("fs_c/sub")?
    fs.remove("fs_c/.hidden")?
    fs.remove("fs_c/b.ail")?
    fs.remove("fs_c")?
```

```ail rules=std.fs.10,std.fs.11,std.fs.12
use std.fs

fn main() !
    fs.write_text("fs_d.txt", "hello")?
    m := fs.metadata("fs_d.txt")?
    print(m.size)                    # 5
    print(m.is_dir)                  # false
    fs.copy("fs_d.txt", "fs_d2.txt")?
    fs.rename("fs_d2.txt", "fs_d3.txt")?
    print(fs.read_text("fs_d3.txt")?)  # hello
    fs.remove("fs_d.txt")?
    fs.remove("fs_d3.txt")?
```

```ail rules=std.env.1,std.env.2,std.env.3,std.env.4,std.env.5,std.env.6
use std.env

fn main()
    print(env.args().len())                      # 0: the harness passes no words
    print(env.get("AIL_SPEC_NOT_SET") else "unset")   # unset
    print(env.cwd().len() > 0)                   # true
    print(env.program().len() > 0)               # true
    print(env.vars().len() >= 0)                 # true
    print(env.home() else "no home")
```

```ail rules=std.path.2,std.path.4
use std.path

fn main()
    print(path.dir("examples/logscan.ail"))      # examples
    print(path.dir("/x"))                        # /
    print(path.dir("plain"))                     # .
    print(path.join("", "data"))                 # data
    print(path.join("a", "/abs"))                # /abs
```

```ail rules=std.io.1,std.io.2,std.io.3,std.io.4
use std.io

fn main()
    line := io.read_line() else "no input"
    print(line)                      # no input: the harness gives an empty standard input
    print(io.read_all().len())       # 0
    io.eprint("to standard error")
    io.exit(0)
```

```ail rules=std.proc.1,std.proc.2
use std.proc

fn main() !
    r := proc.run("sh", ["-c", "printf hi"])?
    print(r.status)                  # 0
    print(r.out)                     # hi
    s := proc.run("sh", ["-c", "exit 3"])?
    print(s.status)                  # 3: a process that fails is still a successful run
    echoed := proc.run("sh", ["-c", "cat"], "b\na\n", 2000)?
    print(echoed.out)                # the input is the standard input
    t := proc.run("sh", ["-c", "sleep 5"], none, 100) else err
        print(err.kind)              # timed_out
        return
    print(t.status)
    u := proc.run("no-such-program-for-ail", []) else err
        print(err.kind)              # not_found
        return
    print(u.status)
```

```ail rules=std.proc.3
use std.proc

fn main()
    print(proc.which("sh") != none)  # true on Linux and macOS
    print(proc.which("no-such-program-for-ail"))   # none
```

```ail norun rules=std.net.1,std.net.3,std.net.4,std.net.5
use std.net

fn main() !
    r := net.get("https://example.com/health") else err
        print("{err.kind}: {err.message}")
        return
    print(r.status)
    p := net.post("https://example.com/api", "[]", "application/json") else err
        print(err.kind)
        return
    print(p.status)
```

```ail rules=std.net.2,std.net.4
use std.net

fn main()
    r := net.get("ftp://example.com/") else err
        print(err.kind)              # bad_url: the scheme is not http or https
        return
    print(r.status)
```

```ail rules=std.time.1,std.time.2
use std.time

fn main()
    start := time.now_ms()
    time.sleep_ms(1)
    print(time.now_ms() >= start)    # true
```

```ail rules=std.random.2,std.random.5
use std.random

fn main()
    random.seed(7)
    print(random.int(3, 3))          # 3: both bounds are inclusive
    print(random.float() < 1.0)      # true
```

```ail norun rules=std.random.5
use std.random

fn main()
    print(random.int(1, 6))          # ail run --deterministic rejects this program
```

```ail rules=std.ui.9,std.ui.14,std.ui.15,std.ui.17
use std.ui

fn main()
    print(ui.RED)                    # the colors are ints
    print(ui.BLACK)
```

```ail norun rules=std.ui.3,std.ui.4,std.ui.10,std.ui.11,std.ui.12,std.ui.13,std.ui.16,std.ui.18
use std.ui

fn main()
    mut w := ui.open("Demo", 40, 5) else err
        print("no window: {err.kind}")
        return
    w.clear(0x202020)
    w.put(1, 1, "Hi", 0xFFFFFF, 0x202020)
    w.put_styled(1, 2, "bold", 0xFFFFFF, 0x202020, ui.Style(bold: true, italic: false, underline: false))
    w.set_cursor(3, 1, Block)
    w.set_title("Demo 2")
    w.set_font_size(18)
    print(w.font_size())
    ui.clipboard_set("copied")
    print(ui.clipboard_get() else "")
    w.present()
    e := w.poll_event() else Close
    match e
        Mouse(_, _, _, _) => print("click")
        Scroll(_) => print("wheel")
        _ => print("other")
    print(w.modifiers().shift)
    w.close()
```

```ail rules=std.ui.19,std.ui.20,std.ui.21,std.ui.22,std.ui.23,std.ui.24
use std.ui
use std.ui.widgets

fn main()
    theme := {"bg": 0x101010, "fg": 0xEEEEEE}
    print(widgets.color(theme, "fg"))
    print(widgets.fuzzy("config.toml", "cfg"))        # true: letters in order
    print(widgets.fit("abcdef", 3))
    list := widgets.ListView.new(["alpha", "beta", "gamma"])
    field := widgets.TextField.new("name", "ann")
    print(field.caret_col(widgets.Rect(col: 0, row: 0, cols: 20, rows: 1)))
    print(list.shown())
    print(list.chosen() else "")
    button := widgets.Button(label: "OK", focused: true)
    print(button.render(widgets.Rect(col: 0, row: 0, cols: 6, rows: 1), theme).len())
    lines := widgets.text_rows(list.render(widgets.Rect(col: 0, row: 0, cols: 12, rows: 3), theme), 12, 3)
    print(lines.len())
```

```ail rules=std.ui.25,std.ui.26,std.ui.27,std.ui.28
use std.ui
use std.ui.widgets

fn press(k str) ui.Event
    Key(key: ui.key_code(k), ctrl: false, alt: false, shift: false)

fn main()
    theme := Map[str, int]()
    area := widgets.Rect(col: 0, row: 0, cols: 20, rows: 4)
    rows := area.rows_of([1, -1, 1])
    print(rows.len())                              # 3: header, body, footer
    halves := rows[1].cols_of([-1, -1])
    print(halves[0].cols + halves[1].cols)         # 20
    print(area.left(30).cols)                      # 20: clamped
    print(area.inset(1).rows)                      # 2
    print(widgets.Label(text: "hi", bold: true).render(rows[0], theme).len())
    mut box := widgets.Checkbox(label: "on", checked: false, focused: true)
    space := press(" ")
    print(box.on_event(space, rows[2]))            # Changed
    print(box.checked)                             # true
    mut radio := widgets.RadioGroup.new(["a", "b"])
    radio.selected = 1
    print(radio.chosen() else "")                  # b
    print(widgets.ProgressBar(done: 1, total: 4).percent())   # 25
    tabs := widgets.Tabs.new(["one", "two"])
    print(widgets.text_rows(tabs.render(rows[0], theme), 20, 1)[0])
```

```ail rules=std.tensor.6
fn main()
    xs := tensor.from([1, 2, 3], [3])
    print(xs.sum())                 # 6: int sums add in index order
    print(xs.dot(xs))               # 14
    print(xs.add(xs).to_list())     # [2, 4, 6]
```

## Examples for the hash, compression, date, zone, net and process rules

```ail rules=std.hash.1,std.hash.2,std.hash.3,std.hash.4,std.hash.5,std.hash.6,std.hash.7
use std.hash

fn main()
    print(hash.sha256("abc"))         # ba7816bf...: the FIPS 180-4 digest
    print(hash.sha384("abc").len())   # 96 hex digits
    print(hash.sha512("abc").len())   # 128 hex digits
    print(hash.hmac_sha256("key", "The quick brown fox jumps over the lazy dog").len())   # 64
    print(hash.hmac_sha384("Jefe", "what do ya want for nothing?").len())   # 96 (RFC 4231 case 2)
    print(hash.hmac_sha512("Jefe", "what do ya want for nothing?").len())   # 128
    print(hash.sha1_legacy("abc"))           # a9993e364706816aba3e25717850c26c9cd0d89d
    print(hash.md5_legacy("abc"))            # 900150983cd24fb0d6963f7d28e17f72
    print(hash.sha3_256("abc").len())   # 64
    print(hash.sha3_512("abc").len())   # 128
    print(hash.crc32("abc"))          # 891568578
    print(hash.hash64("abc") == hash.hash64("abc"))   # true: the same on every run
    print(hash.sha256_bytes("abc").len())   # 32: the raw digest as bytes
    print(hash.sha256_bytes("abc").hex() == hash.sha256("abc"))   # true
```

```ail rules=std.compress.1,std.compress.2,std.compress.3,std.compress.7
use std.compress

fn main() !
    packed := compress.gzip("hello hello hello")
    print(packed.len() > 0)
    print(compress.gunzip(packed)?.to_str() else "")        # hello hello hello
    raw := compress.deflate("abc")
    print(compress.inflate(raw)?)                      # b"abc"
    z := compress.zlib("abc")
    print(z[0])                                        # 120: the zlib header 78 9c
    print(compress.unzlib(z)?)                         # b"abc"
```

```ail rules=std.compress.2
use std.compress

fn main()
    text := compress.inflate(b"\x01\x02\x03") else err
        print(err.kind)               # corrupt: malformed data
        b""
    print(text.len())
```

```ail norun rules=std.compress.4,std.compress.5,std.compress.6
use std.compress

fn main() !
    compress.gzip_file("notes.txt", "notes.txt.gz")?
    compress.gunzip_file("notes.txt.gz", "notes2.txt")?
    compress.zip_dir("site", "site.zip")?
    compress.unzip("site.zip", "unpacked")?
    print("done")                     # the system gzip and unzip read this output
```

```ail norun rules=std.net.6,std.net.7
use std.net

fn main() !
    mut o := net.options()
    o.headers["accept"] = "text/plain"
    o.max_redirects = 0               # a redirect is returned, not followed
    r := net.request("GET", "https://example.com/", o)?
    print(r.status)
```

```ail norun rules=std.net.8,std.net.9,std.net.10,std.net.11
use std.net

fn main() !
    srv := net.serve("127.0.0.1:0")?
    print(srv.addr())
    ex := srv.accept()?
    ex.respond(net.Response(status: 200, headers: {}, body: "ok"))?
```

```ail norun rules=std.net.12,std.net.13,std.net.14,std.net.15
use std.net

fn main() !
    l := net.listen("127.0.0.1:0")?
    c := net.connect("127.0.0.1", 80)?
    t := net.connect_tls("example.com", 443)?
    print(l.addr())
```

```ail norun rules=std.proc.4,std.proc.5,std.proc.6,std.proc.7
use std.proc

fn main() !
    c := proc.start("sh", ["-c", "cat"])?
    c.stdin.send("hello")
    c.stdin.close()
    for line in c.out
        print(line)
    status := proc.wait(move c)?
    print(status)
    d := proc.start("sh", ["-c", "sleep 60"])?
    print(proc.kill(move d))          # 137 on Unix
```

```ail norun rules=std.proc.5
use std.proc

fn main() !
    c := proc.start("sh", ["-c", "echo err 1>&2"])?
    msg := c.err.recv()               # `none` once the stream ends
    print(msg)
    status := proc.wait(move c)?
    print(status)
```

```ail rules=std.date.1,std.date.2,std.date.3,std.date.4,std.date.5
use std.time.date

fn main()
    d := date.Date(year: 2024, month: 2, day: 29)
    print(d.iso())                                   # 2024-02-29
    print(d.days())                                  # 19782
    print(d.weekday())                               # 4: a Thursday
    print(d.yday())                                  # 60
    print(date.Date.from_days(0).iso())              # 1970-01-01
    print(date.Date.new(2023, 2, 29) == none)        # true: no such day
    print(d.add_days(365).iso())                     # 2025-02-28
    print(d.since(date.Date(year: 2024, month: 1, day: 1)))   # 59
    print(date.Date(year: 2024, month: 1, day: 31).add_months(1).iso())   # 2024-02-29
    print(d.add_years(1).iso())                      # 2025-02-28
    print(date.is_leap(1900))                        # false
    print(date.days_in_month(2023, 2))               # 28
```

```ail rules=std.date.6,std.date.7,std.date.8,std.date.9,std.date.10,std.tz.1,std.tz.2
use std.time.date
use std.tz

fn main() !
    a := date.utc(1700000000000)
    print(a.iso())                                   # 2023-11-14T22:13:20Z
    b := date.at(1700000000000, "Europe/Paris")?
    print(b.iso())
    print(a.unix_ms() == b.unix_ms())                # true: the same instant
    print(a == b)                                    # false: the fields differ
    print(a.before(b))                               # false
    print(a.in_zone("UTC")?.hour)
    print(a.format("%Y-%m-%d %H:%M:%S %a %b"))
    print(tz.offset("Europe/Paris", 1700000000) else 0)
    print(tz.system().len() > 0)
```

```ail rules=std.date.7,std.date.15
use std.time.date

fn main()
    z := date.at(0, "No/Such_Zone") else err
        print(err)                                   # DateError: the zone is unknown
        return
    print(z.iso())
```

```ail norun rules=std.date.11,std.date.12
use std.time.date

fn main()
    now := date.now()                                # reads the clock: --deterministic rejects it
    later := now.add_ms(1000)
    print(later.before(now))
```

```ail rules=std.date.13,std.date.14,std.date.15
use std.time.date

fn main() !
    d := date.parse_date("2024-03-10")?
    print(d.iso())                                   # 2024-03-10
    t := date.parse_iso("2024-03-10T08:30:00.123+02:00")?
    print(t.iso())                                   # 2024-03-10T08:30:00.123+02:00
    local := date.parse_in("2024-03-10 08:30", "Europe/Paris")?
    print(local.iso())
    bad := date.parse_iso("2024-03-10T08:30") else err
        print(err)                                   # no offset: an error
        return
    print(bad.iso())
```

```ail rules=std.tz.3
use std.tz

fn main()
    print(tz.system().len() > 0)                     # "UTC" on Windows unless TZ names a zone
    print(tz.offset("UTC", 0) else 0)                # 0
```

## Examples for bytes I/O

```ail rules=std.fs.13,std.fs.14
use std.fs

fn main() !
    fs.write_bytes("spec-bytes.bin", b"\x00\xffhi")?
    print(fs.read_bytes("spec-bytes.bin")?)
    fs.append_bytes("spec-bytes.bin", b"!")?
    print(fs.read_bytes("spec-bytes.bin")?)
```

```ail norun rules=std.io.5
fn main()
    data := io.read_bytes()                 # reads the rest of standard input, undecoded
    print(data.len())
```

## Tool servers: `std.mcp`

**std.mcp.1** — `use std.mcp` provides `connect(cmd str, args List[str]) Client !
McpError`. It starts the program as `proc.start` does (`std.proc.4`) and speaks
MCP (the Model Context Protocol) to it as JSON-RPC 2.0 over its standard input
and output, one JSON message per line. A `Client` is a unique value
(`own.uniq.1`) that owns the server process; a server still running when
the program ends is killed then (`std.proc.7`). Tests need no network: the server is any
program that speaks the protocol. *(ADR 1091)*

**std.mcp.2** — `connect` sends `initialize` with protocol revision
`2025-03-26`, waits for the reply, then sends the `notifications/initialized`
notification. A server that can't start fails with kind `Start`. *(ADR 1091)*

**std.mcp.3** — `c.tools() List[Tool] ! McpError` is the server's `tools/list`,
following `nextCursor` until there is none, for at most 1,000 pages: a server
that names a next page after that fails with kind `Rpc`. `struct Tool { name str,
description str, schema Json }`; `description` is `""` and `schema` is `Null`
when the server gives none. *(ADR 1091)*

**std.mcp.4** — `c.call(name str, args Json) Json ! McpError` is `tools/call`
with `args` (a `Json` object) as the arguments. It returns the reply's
`structuredContent` when it has one, and otherwise the whole `result` object.
*(ADR 1091)*

**std.mcp.5** — `mcp.text(result Json) str` joins the `text` blocks of a result's
`content` with newlines. A result whose `isError` is true fails `call` with kind
`Tool` and that text as the message. *(ADR 1091)*

**std.mcp.6** — A line from the server that is not JSON, has no `id` or has an
`id` other than the pending request's is skipped, so notifications and log
lines don't disturb a call; an `id` that is not a whole number (text, a
fraction, `1e300`) is another id. A request the server makes while the client
waits is answered, whatever its `id`: `ping` with an empty result, any other
with error -32601, since the client offers no capabilities. A reply with an
`error` member fails with kind `Rpc`; the message is the server's text and
`(code N)`, with `N` 0 when the code is not a whole number. Nothing a server
sends traps the client. *(ADR 1091)*

**std.mcp.7** — `McpError` is an error with `kind McpKind` and `message str`
(ADR 1068). `enum McpKind` has the variants `Start`, `Rpc`, `Tool` and
`Timeout`; a server that has exited fails with `Timeout`, not a kind of its
own. A request
waits at most 30 seconds for its reply (`c.set_timeout(ms int)` changes it),
counted from when it was sent: lines that are skipped (`std.mcp.6`) do not
extend the wait;
when the time runs out or the server has exited it fails with kind `Timeout`,
and the message ends with ` (server stderr: ...)`, the first ten lines the
server wrote to its standard error joined with ` | `, when there are any.
*(ADR 1091)*

**std.mcp.8** — `c.close()` takes the client with `move` and closes the server's
standard input, waits up to 2 seconds for the server to end, and then kills it
(`std.proc.7`), so no server is left after `close`. *(ADR 1091)*

```ail norun rules=std.mcp.1,std.mcp.2,std.mcp.3,std.mcp.4,std.mcp.5,std.mcp.6,std.mcp.7,std.mcp.8
use std.mcp

fn main() !
    mut c := mcp.connect("my-mcp-server", ["--stdio"])?
    for t in c.tools()?
        print("{t.name}: {t.description}")
    args := Json.Obj([JsonMember(key: "text", value: Json.Str("hi"))])
    r := c.call("echo", args) else err
        print("{err.kind}: {err.message}")
        return
    print(mcp.text(r))
    c.close()
```

### `std.csv` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on std.csv.10

A field is quoted when it holds `d.sep`, `d.quote`, `\n` or `\r`, a backslash under `d.backslash`, or always under `d.always`; each row ends with `d.eol`. A row of one empty field is written as two quote characters. `write` is `write_with(rows, dialect())`.

#### More on std.csv.12

Only the current row is held, so memory does not grow with the file. Blank lines add no row; a quoted field may span lines, and each break reads as `\n`. The errors and their `row` numbers are those of `parse` and `records`. `r.close()` ends the reader; dropping it does the same. A bare `\r` inside a line is not a line ending here.

#### More on std.csv.8

`csv.dialect()` is comma, `"`, doubled quotes, `"\n"`, quote only when needed; `csv.tsv()` has `'\t'` as the separator and `csv.semicolon()` `';'`. Change a field of a `mut` copy.

#### More on std.csv.9

With `d.backslash`, a backslash inside quotes takes the next character literally and a doubled quote is no longer one quote. `parse(text)` is `parse_with(text, dialect())`. Reading is linear in the text.

#### More on std.csv.14

Any other field type is a compile-time error naming the field.

### `std.toml` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on std.toml.10

An array is written on one line, `[1, "a"]`, and an `Obj` inside an array or below an array that is not an array of tables is an inline table `{ k = v }`, `{}` when empty.

#### More on std.toml.9

A blank line goes before each header, none at the top, and the text ends in a line break. An empty `Obj` gives `""`. Because values come before tables, a member that sat after a table in `j` comes first when the text is read again; every other member keeps its place, so `parse(write(j))` has the members of `j`.

#### More on std.toml.11

A `Num` that is whole and below 1e15 in size is an integer (`8000`), any other is a float (`0.25`, `1e-7`); infinity and NaN are `inf`, `-inf` and `nan`. A `Bool` is `true` or `false`.

#### More on std.toml.13

Integers have no leading zeros (`01`), and a `_` sits only between two digits (`1__0`, `_1`, `1_`); an integer that does not fit 64 bits fails. A float has digits on both sides of its point (`1.`, `.5`) and after its exponent. `inf` and `nan` (with an optional sign) read as `Num`. A date, time or date-time has two-digit fields in range (a day that exists in its month and year, an hour below 24, a minute below 60, a second up to 60) and one `T`, `t` or space between date and time; a time needs seconds, and a date alone takes no offset. A control character other than a tab, in a string or a comment, fails, as does a carriage return that is not part of a line break and a backslash before a space in a `"""` string unless it ends the line. A multi-line string may end in one or two quotes before the closing three. A bare key is ASCII letters, digits, `_` and `-`. An inline table has no trailing comma. A key or header of more than 512 parts fails, and so do arrays and inline tables nested more than 512 deep, so no text makes `parse` recurse without bound.

#### More on std.toml.14

The following fail: `[a]` twice, `[a.b]` after `a.b` was made by a dotted key, a dotted key into a table a header defined, a key or header that extends an inline table or a fixed array (`a = []` then `[[a]]`), `[[a]]` on a name that holds a table or a fixed array, and a duplicate key. A header may still add a sub-table to a table made by dotted keys (`[a]`, `b.c = 1`, `[a.b.d]`), and `[a.b.c]` may come before `[a]`.

### `std.yaml` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on std.yaml.11

Any value that is not a non-empty map or list is written on one line: `null`, `true`, a number, a string, `{}`, `[]`. A list inside a list, and a map or list inside a one-line list or map, is written in flow style (`[a, b]`, `{k: v}`). A scalar document is one line.

#### More on std.yaml.15

A flow collection has no empty entry (`[a,, b]`, `[, a]`), no lone `-` or `?` entry (quote it), and its continuation lines are indented more than the key that holds it (a top-level flow collection may continue at column 0); `---` and `...` cannot sit inside one. A plain scalar does not start with `#`, `%`, `@` or a backtick. A block scalar whose leading blank lines hold more spaces than its first text line fails. A block scalar keeps the spaces of a line that reach past its indentation, so such a line of spaces is text, and `|+` keeps exactly the blank lines that follow it. `-` and `:` may be followed by a tab instead of a space, but a tab cannot separate `-` from a nested map or list. A lone `...` is an empty document, and `---` followed by another document marker is several documents (refused, std.yaml.7).

### `std.compress` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on std.compress.12

The whole stream must be one Brotli stream with zero padding bits. It has no effects and, like `inflate`, fails with `too_big` past 2^30 bytes (`std.compress.4`). There is no Brotli encoder.

#### More on std.compress.14

It has no effects. A frame that needs a dictionary fails with `unsupported` and `zstd dictionaries are not supported`; a content checksum mismatch fails with `checksum` and `zstd content checksum mismatch`; output past `std.compress.4`'s limit fails with `too_big` and `output exceeds the size limit`. Other malformed input fails with `corrupt` and exactly one of: `not zstd data` (no frame magic at the start), `unexpected end of compressed data`, `reserved zstd header bit set`, `invalid block type`, `block too large`, `invalid literals header`, `invalid Huffman table`, `invalid FSE table`, `missing previous Huffman table`, `missing previous FSE table`, `corrupt bitstream`, `invalid sequence`, `sequence uses more literals than the block has`, `offset reaches before the start of the output`, `frame content size mismatch`, or `extra bytes after the end of the compressed data`.

#### More on std.compress.15

It never fails, has no effects and gives the same bytes on every platform. The frame is made of blocks of up to 128 KiB, each the smallest of raw, RLE and compressed, so the output is never much larger than the input. A compressed block has Huffman-coded literals and its sequences coded with FSE (the smaller of the predefined tables and tables fitted to the block); matches come from LZ77 over hash chains with a 1 MiB window, greedy at level 1 and with one step of lazy matching from level 3, searching deeper as the level rises. The frame has no checksum. Up to 8 MiB it is a single segment; beyond that it declares a 1 MiB window. Every conforming decoder reads it. Ratio is within a few per cent of the reference encoder's at the same level (repeat offsets are not used).

#### More on std.compress.16

It never fails, has no effects and gives the same bytes on every platform. Each meta-block of up to 256 KiB is the smaller of compressed and uncompressed. A compressed one has one block type per category, one prefix code each for literals, commands and distances, no context modelling and no static dictionary, and matches from the same finder as `zstd`; the output is never more than 3 bytes per meta-block and 2 more than `data`. Every conforming decoder reads it.

#### More on std.compress.17

`history` is the bytes the stream already carries; matches may reach into its last 32 KiB (the stream's context), and they are not written again. The pieces from successive calls, each given the bytes before it as `history`, are concatenated and closed by a final block (`03 00` is an empty one) to make one valid stream, which `inflate` and any DEFLATE decoder read. With an empty `history` the piece stands alone. It never fails, has no effects, and the same input gives the same output on every platform.

### `std.kv` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on std.kv.12

After a stop the file holds every change of the batch or none (`std.kv.5`: a cut-short or corrupt record ends the replay). The changes apply in order, so the last change on a key wins. An empty batch writes nothing. On a failure the store is as it was. A body of 4 GiB or more fails with `KvError`. A file with a batch record is not readable by a version of `std.kv` older than this rule.

### `std.args` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on std.args.12

`many(name, short, help)` is an option that may repeat; `Args.all(name) List[str]` gives every value in order (empty when absent) and `Args.get` the last; `usage` marks it `(repeatable)`. `from_env` works on both. A short word may bundle switches (`-vq`) and may end in an option, whose value is the rest of the word (`-j4`) or the next word. An unknown switch inside a bundle is `unknown option -x in -vx`.

#### More on std.args.13

`--help` counts as a known option and `help` as a known command. Nothing close gives the plain message.

#### More on std.args.14

Another shell is an `ArgsError`.

### `std.net` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on std.net.51

The answer is `permessage-deflate; client_no_context_takeover`, with `server_no_context_takeover` added when the client offered it. `recv` then accepts a data message with RSV1 set, and inflates it no further than `max_size` bytes (`compress.inflate_max`, `std.compress.4`; kind `TooBig`, code 1009); one that does not inflate closes with 1002 (`Protocol`). RSV1 on a control or continuation frame, or without the extension, is a protocol violation (`std.net.40`). Messages this side sends are compressed (`std.net.52`).

#### More on std.net.52

The compressor's window is the 32 KiB last sent, carried from message to message (context takeover), unless the client offered `server_no_context_takeover`, when every message stands alone. `send_text_parts` and `send_binary_parts` join the parts and send one compressed frame, since the extension compresses messages, not fragments. Pings, pongs and close frames are never compressed. A peer's own context takeover is not offered: the answer carries `client_no_context_takeover` (`std.net.51`).

#### More on std.net.53

The server no longer manages it: it is not kept alive, has the default timeout (`std.net.10`), and the caller reads and writes it and closes it. Bytes the client sent after the request are returned by the first reads. The exchange counts as answered, so `ex.respond` fails with kind `other`, and so does a second `hijack`. `websocket.upgrade(conn, method, path, headers) WebSocket ! WsError` answers the opening handshake of a request that was already read, as `Server.accept` does (`std.net.34`); a bad one is answered `400` or `426` and `conn` closed.

#### More on std.net.61

`c.number()` is the wire number 0 to 16, `c.name()` the name as `NOT_FOUND`, and `code_from_number(n)` is `Unknown` outside 0 to 16. A call that ends with a code other than `Ok` fails with `error struct GrpcError { status Status }`, `Status { code, message }`.

#### More on std.net.63

A flag byte other than 0 or 1 fails with `Internal`, the flag 1 (compressed) with `Unimplemented`, and a length over `max_size` (4 MiB by default) with `ResourceExhausted`. `pending()` is true when part of a message is buffered.

#### More on std.net.64

`encode_message` and `decode_message` escape a `grpc-message`: bytes outside 0x20 to 0x7e, and `%`, become `%XX`.

#### More on std.net.66

A handler that returns normally ends the call with `Ok`, one that fails with a `GrpcError` ends it with that status, and a path with no handler ends with `Unimplemented`. A request that is not `POST` with `content-type` `application/grpc` (or `application/grpc+...`) is answered `415`.

#### More on std.net.67

`call.recv() bytes? ! GrpcError` gives the client's next message, none after the last; a stream that fails is `Unavailable`, one that ends inside a message `Internal`, and the framing failures are those of `std.net.63`. `call.send(msg)` sends the response headers (status 200, `content-type: application/grpc`, and the entries of `call.set_header`) before the first message, then the framed message. `call.set_header` fails with `Internal` once headers are sent; `call.set_trailer` adds a trailer.

#### More on std.net.68

`s.serve_conn(conn net.Conn) ! http2.H2Error` serves one connection with `http2.serve_streams` (`std.net.http2.12`), one call at a time.

#### More on std.net.69

`l` is `net.listen(addr)` for h2c, or `net.listen_tls_alpn(addr, cert, key, ["h2"])` for gRPC over TLS.

#### More on std.net.70

A `Client` runs one call at a time; `start` while a call is unfinished fails with `FailedPrecondition`. The client handles SETTINGS, WINDOW_UPDATE, PING, GOAWAY, RST_STREAM and CONTINUATION, and respects the server's flow-control windows when it sends.

#### More on std.net.72

Unary, server-streaming, client-streaming and bidirectional calls are all `start` with `send` and `recv` in the order the method needs. A deadline (`timeout_ms`) is checked with `time.mono_ns()` before every read; when it passes the call sends RST_STREAM CANCEL and fails with `DeadlineExceeded`. A frame over 16384 bytes, one whose length its type does not allow, a `SETTINGS_MAX_FRAME_SIZE` outside 16384 to 16777215, a header block over 65536 bytes or more than 1000 response fields after the headers fails the call with `Internal`.
