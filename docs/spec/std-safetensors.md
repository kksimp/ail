# Standard library: `std.safetensors`

Chapter key: `std`

> **Status:** Experimental. Specified and implemented in AIL (ADR 1632, number provisional until the integrator assigns it).

The safetensors weight file, read in place: an 8-byte little-endian header
length, a JSON header that names each tensor's dtype, shape and byte range, then
the data. `read` checks the header against the file; the bytes stay the caller's
(typically `fs.map(path)`), so a file of many gigabytes is never copied. Every
function is pure (`eff.infer.1`). The module is written in AIL and is in scope
without `use` (`std.use.4`); `safetensors.read(...)` names it.

**std.safetensors.1** — `read(file bytes) Header ! SafetensorsError` reads the
header of `file`. `Header.tensors` lists every tensor (`Entry`) in the header's
order; `Header.metadata` holds the `__metadata__` string pairs in their order.
*(ADR 1632)*

```ail tool=run,FILE expect=["w"] rules=std.safetensors.1
fn main() !
    hdr := "\{\"w\": \{\"dtype\": \"F32\", \"shape\": [1], \"data_offsets\": [0, 4]}}"
    mut b := List[u8]()
    b.push_u64_le(hdr.len().to_u64())
    b.push_bytes(hdr.to_bytes())
    b.push_f32_le(0.5)
    h := safetensors.read(bytes.from_list(b))?
    print([t.name for t in h.tensors])
```

**std.safetensors.2** — An `Entry` has `name`, `dtype` (the header's text, such
as `"BF16"`), `shape` (`[]` for a scalar), `start` (its first byte counted from
the start of the file, not from the data) and `len` (its bytes). `e.count()` is
the product of the shape, 1 for a scalar. `h.get(name)` is the entry named
`name`, or `none`. *(ADR 1632)*

**std.safetensors.3** — `dtype_size(dtype str) int` is the bytes one number
takes: 8 for `F64`, `I64`, `U64`; 4 for `F32`, `I32`, `U32`; 2 for `F16`,
`BF16`, `I16`, `U16`; 1 for `BOOL`, `U8`, `I8`, `F8_E4M3`, `F8_E5M2`; 0 for any
other text. *(ADR 1632)*

**std.safetensors.4** — `e.data(file)` is the entry's bytes, a slice of `file`.
`e.floats(file) List[float] ! SafetensorsError` widens an `F64`, `F32`, `F16` or
`BF16` entry exactly to doubles, in the file's (row-major) order; any other
dtype is an error that names it. *(ADR 1632)*

```ail tool=run,FILE expect=[1.0, -2.0] rules=std.safetensors.4
fn main() !
    hdr := "\{\"h\": \{\"dtype\": \"F16\", \"shape\": [2], \"data_offsets\": [0, 4]}}"
    mut b := List[u8]()
    b.push_u64_le(hdr.len().to_u64())
    b.push_bytes(hdr.to_bytes())
    b.push_u16_le(0x3c00)
    b.push_u16_le(0xc000)
    f := bytes.from_list(b)
    h := safetensors.read(f)?
    e := h.get("h") else return
    print(e.floats(f)?)
```

**std.safetensors.5** — `read` refuses, with a `SafetensorsError` whose `why`
names the tensor and the fault: a file under 8 bytes; a header length that does
not fit the file; a header that is not UTF-8, not JSON or not an object; a
`__metadata__` that is not an object of strings; a name given twice; an entry
with no or an unknown dtype, a shape that is not non-negative whole numbers, or
`data_offsets` that are not two numbers `[a, b]` with `0 <= a <= b <=` the data
bytes; and an entry whose `b - a` is not `count() * dtype_size(dtype)`. Overlap
between entries and unused data bytes are not checked. *(ADR 1632)*

**std.safetensors.6** — The module never copies tensor data: `read` keeps only
names, shapes and offsets, `data` is a slice, and `floats` reads the one entry
asked for. Quantized formats that store each matrix as several tensors (packed
integers plus scales) are read entry by entry with `data`; the module does not
interpret them. *(ADR 1632)*
