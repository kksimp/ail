# Everyday-ops and std benchmarks

What ordinary programs do, in AIL and in C, Rust, Go (and Python for the older std rows): strings, maps
and sets, JSON, regex, file I/O and sorting, plus the std modules (gzip, csv, url, xml, sha, db). Method
follows `tools/perfbench/race.py`: the same algorithm and the same printed bytes in every twin (a differing
column is `DIFF` and dropped), whole-process wall time, median of the runs, ratios on the best run, and the
peak RSS of each process. Each AIL program is written the way the language card teaches, not tuned.

Run (quiet host, load below 3; the Mac needs Homebrew python for `>= 3.10`):

    tools/bench/std/run.sh                    # writes tools/bench/std/out/std-results.{md,json}
    tools/bench/std/run.sh --runs 3 json_big
    tools/bench/std/run.sh --scale 0.1        # smoke run
    tools/bench/std/profile.sh json_big       # callgrind top 10 of the AIL side (valgrind)

`run.sh` sets itself up: PCRE2 (apt or brew), yyjson 0.10.0 into `out/deps`, the Rust crates through cargo
(`rust/Cargo.toml` and its `Cargo.lock`). The libraries are benchmark-only and never linked into AIL (ADR 0010).

| group | program | AIL | C | Rust | Go |
|---|---|---|---|---|---|
| strings | `str_lines` split and join lines and words | `split`, `join` | `memchr` | `split`, `join` | `strings` |
| | `str_replace` count, replace, find | `count`, `replace`, `find`, `rfind` | `memmem` | `str` | `strings` |
| | `str_builder` concat in a loop | push pieces, `join` | `malloc` per piece, then one copy | `format!` into `Vec`, `concat` | slice, `strings.Join` |
| | `str_case` trim, upper, lower | `trim`, `to_upper`, `to_lower` | `ctype.h` | `str` | `strings` |
| | `num_text` int and float to text | interpolation, `:.3` | `snprintf` | `to_string`, `format!` | `strconv` |
| | `text_num` text to int and float | `to_int`, `to_float` | `strtol`, `strtod` | `parse` | `strconv` |
| | `utf8_walk` character walk | `chars` | hand decoder | `chars` | `range` |
| maps | `map_mix` insert, get, remove | `Map[int, int]` | `c/hmap.h` | `HashMap` (+ FxHash) | `map` |
| | `map_counts` counting, int and str keys | `Map` | `c/hmap.h` | `HashMap` (+ FxHash) | `map` |
| | `map_struct` update struct fields in a map | `m[k].f += x` | `c/hmap.h` + array | `entry` (+ FxHash) | `map` of pointers |
| | `set_member` membership, int and str | `Set` | `c/hmap.h` | `HashSet` (+ FxHash) | `map` |
| | `map_iter` iterate a large map | `for k, v in m` | `c/hmap.h` | `HashMap` (+ FxHash) | `map` |
| JSON | `json_big` parse 20 MB, walk, write | `parse_json`, `to_text` | yyjson | `serde_json::Value` | `encoding/json` |
| | `json_small` one small object a line | `parse_json` | yyjson | `serde_json::Value` | `encoding/json` |
| | `json_parse` records built, parsed, written, parsed | `parse_json` | yyjson | `serde_json` | `encoding/json` (typed) |
| | `json_big_view`, `json_small_view`, `json_parse_view`: the three above with the read-only reader, same output | `parse_json_view` (ADR 1704) | read against the rows above | | |
| regex | `regex_literal` `hello[a-z]*` | `std.regex` | PCRE2 JIT | `regex` | `regexp` |
| | `regex_alt` `apple\|banana\|cherry` | `std.regex` | PCRE2 JIT | `regex` | `regexp` |
| | `regex_class` `[A-Z][a-z]+ [0-9]+` | `std.regex` | PCRE2 JIT | `regex` | `regexp` |
| | `regex_capture` four groups | `find_all`, `captures` | PCRE2 JIT | `captures_iter` | `regexp` |
| | `regex_scan` find all, replace | `std.regex` | PCRE2 JIT | `regex` | `regexp` |
| file I/O | `io_read_whole` read and count lines | `fs.read_bytes` | `fread` | `fs::read` | `os.ReadFile` |
| | `io_read_lines` read by line | `file.open`, `read_line` | `getline` | `BufReader::lines` | `bufio.Scanner` |
| | `io_write_lines` write 5M formatted lines | `file.create`, `write_line` | `fprintf` | `BufWriter`, `writeln!` | `bufio`, `Fprintf` |
| | `io_binary` 64 KiB blocks out and in | `write_bytes`, `read_into` | `fwrite`, `fread` | `write_all`, `read` | `Write`, `ReadFull` |
| | `io_dir_walk` list a tree, sizes | `fs.walk`, `metadata` | `nftw` | `read_dir` | `filepath.WalkDir` |
| sort | `sort_ints` ints and strings | `sorted` | `qsort` | `sort` | `sort` |
| | `sort_floats` floats | `sorted` | `qsort` | `sort_by(total_cmp)` | `slices.Sort` |
| | `sort_structs` by int key, then name | `sorted(by: ...)` | `qsort` | `sort_by` | `slices.SortFunc` |
| std | `gzip_roundtrip`, `csv_parse`, `url_parse`, `sha_hmac`, `xml_parse`, `db_rows` | std modules | zlib (gzip) | `flate2`, `csv`, `url` | stdlib |

Every twin keeps what the AIL program keeps: `str_builder` holds the pieces and joins them, `csv_parse`
holds all rows.

Inputs: `NAME.args` is a size; `NAME.data` (`KIND SIZE`) names an input the harness generates once per size
(deterministic: `text`, `utf8`, `nums`, `json`, `ndjson`, `tree`; see `gen_*` in `std.py`) and passes as the
last argument. `--scale` multiplies both. Generated JSON has keys in byte order and no escapes, so every
library writes the same text back. Map programs print order-free checksums. The `rustfx` column (Rust with
`rustc_hash::FxHashMap`) is shown beside the default hasher and is not the bar for `red`.

Columns: `ail` (default threads), `ail1t` (`AIL_THREADS=1`), `c` (`gcc -O2`, flags in `NAME.cflags`:
`@yyjson`, `@pcre2`), `rust` and `rustfx` (cargo release), `go`, `python`. `red` marks a row where `ail1t`
is more than 5% slower (`time`) or larger (`mem`) than the best of C and Rust. Peak RSS comes from the
`runrss.c` launcher (a child forked from Python would count Python's pages).

Not covered yet: HTTP server and client throughput (needs a load generator), brotli, zstd, text diff,
CBOR/msgpack, markdown, decimal.
