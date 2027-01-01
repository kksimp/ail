# Standard library: `std.gpu`

Chapter key: `std`

> **Status:** Experimental (ADR 1319, kksimp/ail#1599). Step 1 of
> ADR 0958: the Metal host runtime, written in AIL over the Objective-C runtime
> and the Metal framework. Metal is macOS only. The MSL generator for `par`
> loops and the offload policy are later steps. Linux has a Vulkan host with SPIR-V kernels (std.gpu.22).

The host side of GPU compute: open the device, make buffers in shared memory,
compile Metal Shading Language (MSL) source at run time, and run a kernel.
Kernel source is a `str` for now; step 2 generates it from `par for` loops.

**std.gpu.1** — `open() Device ! GpuError` opens the system's default GPU and
makes one command queue. On Linux it opens a Vulkan device (std.gpu.22). On a host with neither (Windows, or Linux without a
Vulkan loader and device) it fails with `GpuError` and a message that starts `std.gpu.1`.
`Device.name() str` is the device's name. *(ADR 1319)*

**std.gpu.2** — A `Device`, `Buffer` and `Pipeline` are plain values holding
Objective-C objects; they are not freed unless the program calls `release`.
*(ADR 1319)*

**std.gpu.3** — `Device.buffer(size) Buffer ! GpuError` makes `size` bytes of
shared memory, zeroed, that the CPU and GPU both see; a non-positive size is a
`GpuError`. `b.size()`, `b.release()`, `b.write_f32(xs)` and `b.read_f32(n)`
(single-precision, `xs` rounded as `to_f32` does), `b.write_i32(xs)` and
`b.read_i32(n)` access the memory from the start of the buffer. `b.same(other)`
is whether two `Buffer` values are the same device buffer. `b.discard()` is
`b.release()` that also gives the memory back where a prepared command buffer
that will not run (`Device.prepare`) still names `b`.
*(ADR 1319, ADR 1913)*

**std.gpu.4** — `Device.pipeline(source, entry) Pipeline ! GpuError` compiles
the MSL `source` and makes a pipeline of its kernel `entry`. A compile error,
or a missing kernel, is a `GpuError` that starts `std.gpu.4` and carries the
Metal compiler's text. `p.release()` frees it. A source the device already
compiled is not compiled again: its library is kept for the device's life, so
the pipelines of one source cost one compile. `dev.translate(kernels)`, on
Vulkan and CUDA, translates a list of `(source, entry)` on every core and keeps
the results, so `pipeline` of the same two only loads them; a kernel that does
not translate is left to `pipeline`, which says why. `dense.open`, `conv.open`
and `conv.open2` do it for their own kernels, and `dense.kernels(dev, kind)` and
`conv.kernels2(dev, kind)` give them to translate several modules' together.
*(ADR 1319, ADR 1705)*

**std.gpu.5** — `Device.run(p, bufs, consts, n) ! GpuError` runs `p` over `n`
threads and waits for it to finish. `bufs` are bound to buffer indices
0, 1, ... in order and `consts` (32-bit integers) to the indices after them. A
kernel reads its thread number as `uint i [[thread_position_in_grid]]`. A
kernel that does not complete is a `GpuError` that starts `std.gpu.5`.
*(ADR 1319)*

```ail rules=std.gpu.1,std.gpu.3,std.gpu.4,std.gpu.5 norun
use std.gpu

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no metal")
        return
    src := "#include <metal_stdlib>\nusing namespace metal;\nkernel void twice(device float* a [[buffer(0)]], uint i [[thread_position_in_grid]]) \{ a[i] = a[i] * 2.0f; }"
    a := dev.buffer(16)?
    a.write_f32([1.0, 2.0, 3.0, 4.0])
    p := dev.pipeline(src, "twice")?
    dev.run(p, [a], [], 4)?
    print(a.read_f32(4))
```

**std.gpu.7** — `Device.run_all(jobs List[Job]) ! GpuError` runs every `Job(p, bufs, consts, n)` of `jobs` in order in one
command buffer and one compute encoder and waits once, so a pass of many small kernels costs one wait instead of one each. A dispatch sees what
the ones before it wrote; a job of `n` 0 is skipped; a failure is a `GpuError` that starts `std.gpu.5`. *(kksimp/ail#1649)*

```ail rules=std.gpu.7 norun
use std.gpu

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no metal")
        return
    src := "#include <metal_stdlib>\nusing namespace metal;\nkernel void twice(device float* a [[buffer(0)]], uint i [[thread_position_in_grid]]) \{ a[i] = a[i] * 2.0f; }"
    a := dev.buffer(16)?
    a.write_f32([1.0, 2.0, 3.0, 4.0])
    p := dev.pipeline(src, "twice")?
    job := gpu.Job(p: p, bufs: [a], consts: [], n: 4)
    dev.run_all([job, job])?
    print(a.read_f32(4))
```

**std.gpu.8** — `gpu.vec([f(..) par for r in 0..n])` is a `gpu.Vec`, a list of `float` that may stay on the GPU. Offloaded
under `--accel` as in std.gpu.6, the dispatch joins the thread's open command buffer and returns at once with no wait,
so a pass of many kernels commits once. A comprehension whose result is a vector, or that reads one with `v.as_list()`, is
offloaded whatever its length (the minimum of std.gpu.6 does not apply), so a short step does not cut a chain of
vectors in two; elsewhere the vector holds the list, so one program runs on every host. A kernel
call takes a vector as `v.as_list()` and binds its buffer without a copy (the dispatches run in program order); when
that call is not offloaded the vector's numbers are read first. `v.to_list()`, `v.get(i)` and `gpu.flush()` commit and
wait; `v.len()` does not. `v.free()` gives the device buffer back. `v.as_list()` traps on a vector that is still on the
device and is read by a call that was not offloaded. A device failure traps at the wait with a message that starts
`std.gpu.8`. Only `float` results; `int` and `f16` vectors are a later step, and std.gpu.57 writes a vector in place.
*(kksimp/ail#1649, ADR 1322)*

```ail rules=std.gpu.8
use std.gpu

fn twice(x List[float], i int) float
    x[i] * 2.0

fn main()
    base := [1.0, 2.0, 3.0]
    a := gpu.vec([twice(base, i) par for i in 0..3])
    b := gpu.vec([twice(a.as_list(), i) par for i in 0..3])
    print(b.to_list())
    a.free()
    b.free()
```

**std.gpu.57** — `v.put(at, xs)` writes the list `xs` into the vector `v` from index `at`, in place, and traps (with a
message that starts `std.gpu.57`) when `at .. at + xs.len()` is not inside `0 .. v.len()`. Under `--accel` (or
`--accel=marked`), `v.put(at, [f(..) par for r in 0..n])` with `v` a local `gpu.Vec` on the device and `f` in the subset
of std.gpu.6 is one dispatch that joins the open command buffer as in std.gpu.8 and writes `v`'s own buffer at
`at + r`: no wait, no new buffer, at any length. The comprehension may read `v` itself as `v.as_list()` only when `at` is
written as `0` and the function reads that list only at the index of its loop parameter, so each thread reads the
element it writes and the result equals the CPU's; anything else is not offloaded and says why (std.gpu.41). Where the
dispatch is not made (no Metal, a vector on the host, a range outside it), the list is computed on the CPU and copied in,
after waiting for the device. `at` is evaluated once. A copy of a device vector shares its buffer, so a `put` through one
is seen through the other. *(kksimp/ail#1649 part 2, ADR 1492)*

```ail rules=std.gpu.57
use std.gpu

fn row(w List[float], pos int, i int) float
    w[i] + pos.to_float()

fn add(x List[float], d List[float], i int) float
    x[i] + d[i]

fn main()
    w := [1.0, 2.0]
    mut kv := gpu.vec_host([0.0, 0.0, 0.0, 0.0])
    kv.put(2, [row(w, 1, i) par for i in 0..2])
    print(kv.to_list())
    d := [0.5, 0.5, 0.5, 0.5]
    kv.put(0, [add(kv.as_list(), d, i) par for i in 0..4])
    print(kv.to_list())
```

**std.gpu.9** — *(experimental, provisional rule number)* `dev.upload(data bytes) Buffer ! GpuError` copies `data` once into
device memory. `dev.u4i8_pipeline()` is the pipeline of the integer kernel of `out.block_u4i8(w, xt, rb, g, r0, r1)`
(`type.bytes.24`), and `gpu.u4i8_job(p, w, xt, out, rb, g, r0, r1, tw)` is its dispatch for `run_all`: `w` the uploaded
packed weights, `xt` the uploaded `acts.block_i8(2 * rb)` (`tw` lanes), `out` a buffer of `(r1 - r0) * (rb / g) * tw` 32-bit
integers, equal element for element to the CPU's `List[int]`, read with `out.read_sums(n)`. The kernel does integer math only,
so it needs no `--accel` to be exact, but the module is only usable where Metal is. Several jobs chain in one command buffer
with no read back between them. `dev.u4i8_pipeline_fast(tw, rows)` and `gpu.u4i8_fast_job(p, w, xt, out, rb, g, r0, r1, tw)` are the
fastest measured form for any `tw` (several rows a thread, 16-bit partial products; `g` a multiple of 16, `rows` is `r1 - r0`), with the same
sums. *(kksimp/ail#1599, ADR 1349)*

```ail rules=std.gpu.9 norun
use std.gpu

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no metal")
        return
    w := dev.upload(b"\x21\x43\x21\x43")?
    x := dev.upload(b"\x01\x02\x03\x04\x01\x01\x01\x01".block_i8(8))?
    out := dev.buffer(4)?
    p := dev.u4i8_pipeline()?
    dev.run_all([gpu.u4i8_job(p, w, x, out, 4, 4, 0, 1, 1)])?
    print(out.read_sums(1))
```

**std.gpu.14** — *(experimental)* `use std.gpu.quant` gives the integer kernels of `out.block_q4_0(w, xt, nb, r0, r1)` and
`out.block_q8_0(w, xt, nb, r0, r1)` (`type.bytes.30`) as dispatches for `run_all`: `quant.q4_0_pipeline(dev)` and
`quant.q8_0_pipeline(dev)` make the pipelines, and `quant.q4_0_job(p, w, xt, out, nb, r0, r1, tw)` and
`quant.q8_0_job(...)` the jobs. `w` is the uploaded matrix (`dev.upload`, rows of `nb` blocks of 18 or 34 bytes), `xt` the
uploaded `acts.block_i8(32 * nb)` with `tw` lanes, and `out` a buffer of `(r1 - r0) * nb * tw` 32-bit integers, equal element
for element to the CPU's `List[int]`, read with `out.read_sums(n)`. The math is integer only, so the sums equal the CPU's
without `--accel`; the module is only usable where Metal is. *(ADR 1352, kksimp/ail#1599)*

**std.gpu.15** — *(experimental)* `quant.q4_k_pipeline(dev)` and `quant.q4_k_job(p, w, xt, out, nb, r0, r1, tw)` are the same
for `out.block_q4_k` (144-byte super-blocks, `acts.block_i8(256 * nb)`); `out` holds `(r1 - r0) * nb * 2 * tw` integers,
`sumi` then `summs` of a block as `type.bytes.30` lays them out. *(ADR 1352)*

**std.gpu.16** — A job of `std.gpu.14` or `std.gpu.15` traps unless `nb >= 1`, `0 <= r0 <= r1` and `tw` is 1, 4, 8 or 16.
Chained jobs, and the kernels of `std.gpu.9`, share one `run_all` with no read back between them. *(ADR 1352)*

**std.gpu.23** — *(experimental)* `quant.q8_0_rows_pipeline(dev, rpt)`, `quant.q4_0_rows_pipeline(dev, rpt)` and
`quant.q4_k_rows_pipeline(dev, rpt)` (`rpt` 1 to 8) make kernels that do `rpt` rows a thread, and
`quant.q8_0_rows_job(p, w, xt, out, nb, r0, r1, tw, rpt)` (and `q4_0_`, `q4_k_`) dispatch them with the `out` layout of
`std.gpu.14` and `std.gpu.15`, so the sums are the same integers. A thread loads the weights of its rows once and the
activations of each lane once for all of them, and adds Q4_0 and Q4_K products in 16-bit lanes (the sums fit). `quant.q8_0_rows_f_pipeline(dev, rpt)` is the Q8_0 kernel with its products in `float` (exact: a block's sums stay below 2^24), dispatched by `q8_0_rows_job`; it is the fastest Q8_0 form on an Apple M2. `quant.q4_0_default_rpt(tw)`, `q8_0_default_rpt(tw)` and `q4_k_default_rpt(tw)` give the `rpt` that was fastest on an Apple M2. A last
group of fewer than `rpt` rows is allowed. `rpt` outside 1 to 8 traps. *(ADR 1352)*

**std.gpu.24** — *(experimental)* `quant.q6_k_pipeline(dev)`, `q5_k_pipeline`, `q3_k_pipeline` and `q2_k_pipeline`, with
`quant.q6_k_job(p, w, xt, out, nb, r0, r1, tw)` and its `q5_k_`, `q3_k_` and `q2_k_` siblings, are the kernels of
`out.block_q6_k`, `block_q5_k`, `block_q3_k` and `block_q2_k` (`type.bytes.34`, `type.bytes.35`): `w` rows of `nb` blocks of 210,
176, 110 and 84 bytes, `xt` the uploaded `acts.block_i8(256 * nb)`. `out` holds `(r1 - r0) * nb * 16 * tw` integers for Q6_K
and Q3_K (the group sums) and `(r1 - r0) * nb * 2 * tw` for Q5_K and Q2_K (`sumi`, `summs`), element for element the CPU's
`List[int]`. The checks of `std.gpu.16` apply. *(ADR 1364)*

```ail rules=std.gpu.14,std.gpu.15,std.gpu.16 norun
use std.gpu
use std.gpu.quant

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no metal")
        return
    w := bytes.from_list([(if k % 18 < 2 then 0 else 0x99).to_u8() for k in 0..36])
    x := bytes.from_list([(3).to_u8() for _k in 0..32]).block_i8(32)
    wb := dev.upload(w)?
    xb := dev.upload(x)?
    out := dev.buffer(8)?
    p := quant.q4_0_pipeline(dev)?
    dev.run_all([quant.q4_0_job(p, wb, xb, out, 1, 0, 2, 1)])?
    print(out.read_sums(2))              # [96, 96]
```

**std.gpu.6** — With `--accel` (`ail run`, `ail build`), a parallel comprehension
`[f(a, b, r) par for r in 0..n]` on macOS, where `f` returns a `float` or an `int` and its
body is in the subset of the MSL emitter (`compiler/msl`), may run on the GPU as one
kernel over `n` threads: `float` lists become `f32` buffers, `int` lists 64-bit integer buffers (an `int` result is a list of 64-bit integers, equal to the CPU's except where the CPU would trap), `bytes` (read with `u8`, `u16_le`, `u32_le`, `i32_le`, `i64_le`, or `f16_le` and `bf16_le` as `float`) are copied once and
kept, except that a whole `fs.map` or `fs.map_shared` view is bound over the file's own pages with no copy, as `Device.map_range` does (std.gpu.54) (a `bytes` buffer stays tied to the object, which the runtime keeps alive; a long `float` or `int` list is kept once it has been seen twice unchanged, and a kept buffer is used again only after every word of the list has been compared with the copy in it, so a changed or different list is never served from another's buffer, ADR 1789), a struct argument's `int` and `float` fields and the lists' lengths are
constants, a sized integer in the body is computed in its own width (`i32` and `u32` as 32-bit integers, which the GPU runs natively, where `int` is emulated 64-bit), a call in the body of a function of the program that is itself in the subset (not recursive, its lists and `bytes` read only) runs inside the kernel, `if` may be a value, `mul_add` is one fused `fma` (type.num.19), and the result is the list of the kernel's results. Kernels are compiled with safe math (`MTLCompileOptions` `mathMode` safe and precise library functions, or fast math off before macOS 15) and `#pragma METAL fp contract(off)`, so no reassociation, no assumption of no NaN or infinity and no contraction of `a * b + c`. The result still differs
from the CPU's by `f32` rounding (ADR 0247) and the device's rounding mode and denormal handling, and an `int` computation that would trap on
the CPU (overflow, division by zero) is not trapped. A kernel whose function is `let`s, one counted `for` that only adds into a `mut` accumulator (`acc += e`, or `acc = acc.wrapping_add(e)`; other `mut` locals the loop changes only by a fixed step a turn), and then the accumulator, runs as one SIMD group of 32 threads a row: when the row takes at least 16 steps, lane `l` adds the steps `lo + l`, `lo + l + 32`, ... in order, and the 32 lane sums are added as the tree of std.gpu.42; a shorter row is added in order by one lane. An `int` sum is the same either way; a `float` sum has this order. *(ADR 1486)* The loop is offloaded only when its work, `n` times the
work of one thread (the emitter's count of operations, with each counted loop's trips taken from the arguments where they
are known and 16 where not), is at least what a dispatch and its wait are worth: 262144 operations (`AIL_GPU_WORK=N` sets
another amount; `AIL_GPU_MIN=N`, set by hand, decides by `n` alone as before, with the minimum `N`), and `AIL_PAR_LOG` prints the terms and, once a device is open, its kind (`[Metal]`, `[Vulkan]` or `[CUDA]`); if Metal is missing, the kernel does not compile or the run fails, the
comprehension runs on the CPU as it was written, and no later loop retries a failed
host. `--deny accel` and `--deterministic` keep every loop on the CPU, whatever `--accel` says.
Without `--accel` nothing is offloaded. *(ADR 1322, ADR 0247, ADR 0958, ADR 1486, ADR 1493)*

```ail rules=std.gpu.6 norun
struct Lin
    rows int
    cols int

fn dot(w List[float], m Lin, x List[float], r int) float
    mut acc := 0.0
    for c in 0..m.cols
        acc += w[r * m.cols + c] * x[c]
    acc

fn mv(w List[float], m Lin, x List[float]) List[float]
    [dot(w, m, x, r) par for r in 0..m.rows]

fn main()
    m := Lin(rows: 2, cols: 2)
    print(mv([1.0, 2.0, 3.0, 4.0], m, [1.0, 1.0]))
```

**std.gpu.22** — *(experimental, provisional rule number)* On Linux `gpu.open()` opens a Vulkan device (the loader
`libvulkan.so`, major version 1, loaded on first use; the best of discrete, integrated, virtual, other and CPU devices that has a
compute queue) instead of failing, and `Device`, `Buffer`, `Pipeline`, `Job`, `run`, `run_all` and `upload` are the
same API as on Metal: buffers are host-visible coherent memory, zeroed, and `run_all` records every job into one
command buffer with a compute barrier after each and waits for the queue. Without a loader, or a device with a compute
queue, `open` fails with a `GpuError` that starts `std.gpu.1`. The shaders are SPIR-V built by the module itself (no
shader compiler): `dev.u4i8_pipeline()` is the `block_u4i8` kernel of std.gpu.9 as SPIR-V, with the same thread for
(row, group, lane) and the same `out` order, and its sums equal the CPU's `out.block_u4i8` exactly (integer math only,
32-bit index arithmetic, so a weight buffer of under 16 GiB). The kernels of `std.gpu.quant` (std.gpu.14 and std.gpu.15: Q8_0, Q4_0, Q4_K) are SPIR-V there too, made by
`dev.quant_pipeline(kind)` (`dev.vulkan()` tells the hosts apart), with the same sums as Metal and the CPU; weight
matrices must be under 8 GiB (Q8_0, Q4_0) or 16 GiB (Q4_K). `u4i8_pipeline_1()` and `u4i8_pipeline_simd()` return the
same pipeline there, and `gpu.u4i8_simd_job` makes the one-lane job of it. The Vulkan kernel needs `rb` and `g` to be
multiples of 4 (`gpu.u4i8_job` traps otherwise). The decode ops of `std.gpu.decode` (std.gpu.10 to std.gpu.13) are SPIR-V there too, with the CPU's bits: native binary64 where the device has `shaderFloat64` and `shaderInt64`, otherwise the same arithmetic in 32-bit integer math (`tools/gpu/msl/sf64.h`, much slower), which `dev.force_soft_f64()` selects on any device. `Device.pipeline(msl, entry)` is a `GpuError` that starts `std.gpu.4`
on Vulkan. Using the module is the program's explicit choice, so `--accel`, which offloads `par` loops under ADR 1322,
stays Metal-only and opt-in. *(ADR 1354, ADR 1349, ADR 0010)*

```ail rules=std.gpu.22 norun
use std.gpu

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no GPU")
        return
    w := dev.upload(b"\x21\x43\x21\x43")?
    x := dev.upload(b"\x01\x02\x03\x04\x01\x01\x01\x01".block_i8(8))?
    out := dev.buffer(4)?
    p := dev.u4i8_pipeline()?
    dev.run_all([gpu.u4i8_job(p, w, x, out, 4, 4, 0, 1, 1)])?
    print(out.read_sums(1))
```

**std.gpu.10** — `use std.gpu.decode` *(experimental)*: the ops of a decode token with the CPU's bits. A number is 8 bytes of
binary64 in a device buffer (`Buffer.write_f64(xs)`, `Buffer.read_f64(n)`, `gpu.f64_halves(x)` for a scalar constant).
Metal has no `double`, so the kernels do each operation in software on the bit pattern (`tools/gpu/msl/sf64.h`): add,
subtract, multiply, divide, square root, comparison, conversion from integers, halves and bfloat16, and `exp` (fdlibm's, as
`x.exp()` computes it on every host). Each rounds to nearest even and is never fused, so a result equals the CPU's
expression operation for operation. `decode.open(dev)` compiles the library once (`Device.library(source)`,
`Library.pipeline(dev, entry)`). An op is a `gpu.Job`; `Job.tg` is its threadgroup size (0: the widest allowed up to `n`; a
size the pipeline does not allow is a `GpuError` that starts `std.gpu.10`). `ops.rms(x, w, y, n, eps, mode)` is
`y[i] = x[i] * k * w[i]` with `k = 1.0 / (ss / n + eps).sqrt()` and `ss` added in order (mode 0) or as `x.dot(x)` (mode 1,
`std.tensor.5`'s order); `ops.rope(v, cs, sn, heads, hd)` rotates in place; `ops.add(a, b, out, n)` and
`ops.swiglu(g, u, out, n)` (`g / (1.0 + (-g).exp()) * u`) are elementwise. *(ADR 1351)*

**std.gpu.11** — `ops.fold(sums, sc, bi, sx, cx, xs, out, rows, groups, tw, lanes, mode, pstride, scales, sfmt)` is the
finished double of each (row, lane) from the 32-bit sums of an integer kernel (`block_u4i8` or another), added over the
groups of the row in order with the CPU's expression: mode 0 (MLX 4-bit, three planes) `acc += s * sx * float(v) + b * xs`;
mode 1 (one plane) `acc += s * (sx * float(v) + cx) + b * xs`; modes 2 and 3 (Q4_0, Q8_0) `acc += d * sx * float(v)` and
`acc += d * (sx * float(v) + cx)`; mode 4 (Q4_K) `acc += sx * (d * float(A) - dmin * float(B))`, with `v = s0 + 256 * s1 +
65536 * s2`; mode 5 is mode 4 with three planes in lanes 0 to 2 (`A = a0 + 256 * a1 + 65536 * a2`, `B` alike; Q4_K, Q5_K,
Q2_K). Modes 6 and 7 (Q6_K) and 8 and 9 (Q3_K), three planes and one plane, fold the 16 sums of a super-block in pairs of
groups with the scales read from the blocks (`sc` is the weights; `d` and the `i8` or 6-bit scales `sa`, `sb` of the pair):
`acc += sa * sx * float(va) + sb * sx' * float(vb)`, or `acc += sa * (sx * float(s) + cx)` then the same for the second
group. `sfmt` 0 reads scales as IEEE halves, 1 as bfloat16. *(ADR 1351)*

**std.gpu.12** — `ops.attn_fast` is `ops.attn` in four dispatches (scores, softmax, block dots, block sums; `scratch` is
`heads * (maxn + hd * ((maxn + 15) / 16))` doubles) with the same numbers and far more threads. `ops.kv_append(k, v, kc, vc, pos, w)` stores `w` numbers as halves (nearest even, as `push_f16_le`) at
position `pos` of caches `kc` and `vc`; `ops.attn(q, kc, vc, scratch, out, n, heads, nkv, hd, maxn)` is the CPU's attention
over a half-precision cache: scores `q.dot_f16_le(k) * (1.0 / hd.sqrt())`, weights `exp(score - max) / sum` with the sum
added in order, output the sum over blocks of 16 positions of the half-valued dot of the weights (`std.tensor.5`'s
order); `ops.argmax(x, out, n)` writes the index of the first largest number. *(ADR 1351)*

**std.gpu.13** — The ops are explicit: using them is the program's choice, `--accel` is not involved, and no op changes
a result of the CPU. `tools/gpu/test_msl.sh` runs the software arithmetic against hardware doubles and every kernel
against the CPU's expression with no GPU. *(ADR 1351)*

```ail rules=std.gpu.10,std.gpu.12,std.gpu.13 norun
use std.gpu
use std.gpu.decode

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no metal")
        return
    ops := decode.open(dev)?
    x := dev.buffer(8 * 4)?
    w := dev.buffer(8 * 4)?
    y := dev.buffer(8 * 4)?
    x.write_f64([1.0, 2.0, 3.0, 4.0])
    w.write_f64([1.0, 1.0, 1.0, 1.0])
    dev.run_all([ops.rms(x, w, y, 4, 0.000001, 0)])?
    print(y.read_f64(4))
```

```ail rules=std.gpu.11 norun
use std.gpu
use std.gpu.decode

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no metal")
        return
    ops := decode.open(dev)?
    sums := dev.buffer(4)?
    sc := dev.buffer(2)?
    bi := dev.buffer(2)?
    sx := dev.buffer(8)?
    cx := dev.buffer(8)?
    xs := dev.buffer(8)?
    out := dev.buffer(8)?
    s := decode.FoldScales(soff: 0, srow: 1, sgrp: 1, boff: 0, brow: 1, bgrp: 1)
    dev.run_all([ops.fold(sums, sc, bi, sx, cx, xs, out, 1, 1, 1, 1, 1, 1, s, 0)])?
    print(out.read_f64(1))
```

**std.gpu.17** — `use std.gpu.layer` *(experimental)*: `layer.open(dev)` compiles the kernels a whole layer needs beside
`std.gpu.decode`, with the same software binary64 (`std.gpu.10`). `lk.pack(x, xt, sx, xs, cols, group)` packs the `cols` doubles
of `x` for a 4-bit product on the device, `group` inputs (a multiple of 16) to a scale: for group `g`, `sx[g]` is
`sa / layer.pack_lim(group)` with `sa` the sum of the magnitudes added in order (`1.0` when it is zero), `xs[g]` the sum
of the inputs added in order, and each input becomes the integer `(x * (1.0 / sx[g])).round()` (`type.num.9`), written as
three digits `d0 + 256 * d1 + 65536 * d2`, each from -128 to 127. `xt` (`4 * cols` bytes) holds the digit planes as three
tokens of `acts.block_i8(cols)` (`type.bytes.24`: 4 lanes, the fourth zero), a group's even inputs before its odd ones,
so it is the `xt` of `gpu.u4i8_job` with `tw` 4, and `ops.fold` with `lanes` 1, `mode` 0 and `pstride` 1 reads the sums,
`sx` and `xs`. `pack_lim(group)` is `33554431 / 15 - group / 2`, which keeps a lane sum under 2^25. *(ADR 1353)*

**std.gpu.18** — `lk.kv_append64(k, v, kc, vc, pos, w)` copies `w` doubles to position `pos` of the binary64 caches `kc` and
`vc` (`w` doubles a position, one position after the other). `lk.attn64(q, kc, vc, scratch, out, n, heads, nkv, hd, maxn, tg)` is
`ops.attn` (`std.gpu.12`) over those caches: scores `q.dot(k) * (1.0 / hd.sqrt())` (`type.coll.36`'s order), weights
`exp(score - max) / sum` with the sum added in order, and feature `f` of a head's output `0.0 + w[0] * v[0][f] + w[1] *
v[1][f] + ...` added in order. `tools/gpu/layer/run.sh` runs a whole layer of these and the ops of `std.gpu.9` to
`std.gpu.13` and compares every vector with the CPU's, on Metal and, with the kernels compiled as C++, on any host. *(ADR 1353)*

**std.gpu.19** — `lk.attn16(q, kc, vc, scratch, blocks, out, n, heads, nkv, hd, maxn, tg)` gives the numbers of `ops.attn`
(`std.gpu.12`) over half-precision caches with every thread of a head's threadgroup at work: each `exp` and each division
is taken on its own thread, the maximum by all of them (the same number in any order), and the dot of every (feature, block
of 16 positions) on its own before a feature's blocks are added in order; only the sum of the weights, which the CPU's
order fixes, is one thread's. `blocks` is scratch of `heads * hd * ((maxn + 15) / 16)` doubles. `tg`, here and in `attn64`,
is the threads of a head's threadgroup, from 1 to 1024 and no more than the device allows for the kernel (more is a
`GpuError` that starts `std.gpu.10`); the result does not depend on it. `layer.ATTN_TG` is a default. *(ADR 1353)*

**std.gpu.20** — `layer.open32(dev)` *(experimental)* compiles the packing of the f32 profile (`std.gpu.25`), and
`k32.pack(x, xt, sx, xs, cols, group)` is `lk.pack` (`std.gpu.17`) in it: `x`, `sx` and `xs` hold 4 bytes a number, every
`+ * /` is one correctly rounded `f32` operation in the same order, the rounding to an integer is to nearest with halves away
from zero, and `xt` has the same digits layout. `sx` and `xs` are read by `Ops32.fold` with `lanes` 1, `mode` 0 and `pstride` 1.
With it a whole layer of the f32 profile stays on the device, and `tools/gpu/layer/layer.ail` compares every vector of that
layer with the same expressions in AIL's `f32`, bit for bit. *(ADR 1369)*

**std.gpu.21** — *(experimental)* Products that share an input may run as one product whose rows are theirs one after the
other (a row's number does not depend on the other rows). Two kernels of `layer.open32` read such an output:
`k32.kv_append_at(qkv, kc, vc, pos, w, off)` is `Ops32.kv_append` with the key at `qkv[off..off + w]` and the value in the
`w` numbers after it, and `k32.swiglu_at(gu, out, n)` is `Ops32.swiglu` with the gate at `gu[..n]` and the up product at
`gu[n..2 * n]`. `Ops32.rope` over `heads + nkv` heads rotates q and k of a stacked q, k, v output in one job, and
`Ops32.attn_fast` reads q at its start. Five more jobs fuse neighbours with the same expressions, so the bits are those of
the separate jobs. The three that pack write a digit plane a buffer (`x0`, `x1`, `x2`: byte `c` of plane `p` is digit `p` of
column `c` in the order of `std.gpu.20`), the form the fused product of `std.gpu.37` reads:
`k32.rms_pack(x, w, x0, x1, x2, sx, xs, cx, n, eps, mode, group, planes, mid)` is `Ops32.rms` in `mode` then the packing of its
output, which is not stored; `k32.swiglu_pack(gu, x0, x1, x2, sx, xs, cx, n, group, planes, mid)` is `swiglu_at` then the packing;
`k32.attn_sum_pack(scratch, x0, x1, x2, sx, xs, cx, n, heads, hd, maxn, group, planes, mid)` replaces the last job of
`Ops32.attn_fast` and packs the attention's output.
`k32.fold_rows(sums, sc, bi, sx, xs, bias, res, out, rows, groups, planes, has_bias, has_res)` is mode 0 of `Ops32.fold`,
then `+ bias[row]` and `res[row] +` where asked.
`k32.rope_qkv(qkv, cs, sn, kc, vc, bias, heads, nkv, hd, pos, has_bias)` is `Ops32.rope` over the q of a stacked output and
`Ops32.rope_kv` over its k and v in one job; with `has_bias` it first adds `bias` (as long as the stacked output) as
`Ops32.add` would, and without it `bias` is not read. `k32.attn_softmax16(scratch, n, heads, hd, maxn)` replaces the second job of `Ops32.attn_fast`: the weights are
`exp32(score - max) / sum` with `sum` the `decode.dot32` of the `exp32` values and ones (the 16-lane order), so its
numbers differ from that job's by the order of one sum; a program and its CPU reference pick one of the two. `k32.attn_blocks(vc, scratch, n, heads, nkv, hd, maxn)` replaces the third job of `Ops32.attn_fast` and makes four
outputs a thread (`hd` a multiple of 4), the same bits. `k32.product(bufs, rows, groups, mode, rb, gb, scales, tpr, rpt, res, has_res, rounds)` is the fused product of `std.gpu.37` for one lane (the
buffers, `rb`, `gb` and `scales` of `quant.fused_u4i8_job`) with the layout of its threads a choice: a threadgroup is `rpt`
rows of `tpr` threads (`rpt * groups` at most 512, `rpt * tpr` at most 1024). A row's first thread adds the terms in
group order, so the bits do not depend on the layout. The job runs the kernel compiled with the smallest threadgroup
memory that holds its terms (`layer.product_slot(rpt * groups)`: 32, 64, 128, 256 or 512 terms). With `has_res` the output is `res[row]` plus the product, the
bits of `Ops32.add` after it; without it `res` is not read. With `rounds` a thread does one group of each round of `tpr` groups
(then `rpt * tpr` is at most 512), the same bits. `group` is from 16 to 64 (a threadgroup is a group) and an RMSNorm's
`n` at most 4096 in these. `planes` 3 is the packing of `std.gpu.20`. `planes` 1 packs one digit from -127 to 127 into `x0`
alone (`x1` and `x2` are not written): `sx[g]` is the group's largest magnitude over 127 (1.0 when that is zero), and the
product costs a third of the integer work at 8 bits an activation in place of 24. *(ADR 1369)*

```ail rules=std.gpu.17,std.gpu.18,std.gpu.19,std.gpu.20,std.gpu.21 norun
use std.gpu
use std.gpu.layer

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no metal")
        return
    lk := layer.open(dev)?
    x := dev.buffer(8 * 16)?
    x.write_f64([0.5 * i.to_float() - 3.0 for i in 0..16])
    xt := dev.buffer(4 * 16)?
    sx := dev.buffer(8)?
    xs := dev.buffer(8)?
    dev.run_all([lk.pack(x, xt, sx, xs, 16, 16)])?
    print(xs.read_f64(1))                # [12.0]
    q := dev.buffer(8 * 16)?
    kc := dev.buffer(8 * 16)?
    vc := dev.buffer(8 * 16)?
    scratch := dev.buffer(8)?
    out := dev.buffer(8 * 16)?
    dev.run_all([lk.kv_append64(x, x, kc, vc, 0, 16), lk.attn64(q, kc, vc, scratch, out, 1, 1, 1, 16, 1, layer.ATTN_TG)])?
    print(out.read_f64(16) == x.read_f64(16))   # true: one position has weight 1.0
    k32 := layer.open32(dev)?
    x32 := dev.buffer(4 * 16)?
    x32.write_f32([0.5 * i.to_float() - 3.0 for i in 0..16])
    sx32 := dev.buffer(4)?
    xs32 := dev.buffer(4)?
    dev.run_all([k32.pack(x32, xt, sx32, xs32, 16, 16)])?
    print(xs32.read_f32(1))              # [12.0]
    gu := dev.buffer(4 * 4)?
    gu.write_f32([0.0, 2.0, 3.0, 5.0])
    act := dev.buffer(4 * 2)?
    kc16 := dev.buffer(2 * 2)?
    vc16 := dev.buffer(2 * 2)?
    dev.run_all([k32.swiglu_at(gu, act, 2), k32.kv_append_at(gu, kc16, vc16, 0, 1, 2)])?
    print(act.read_f32(1))               # [0.0]: 0.0 / (1.0 + exp32(0.0)) * 3.0
```

**std.gpu.25** — `decode.open32(dev)` *(experimental)*: the ops of std.gpu.10-12 with single-precision numbers, which the GPU does
natively, so a token costs a small part of the exact profile's. The profile is its order of operations: every `+ - * /` and
`sqrt` is one correctly rounded `f32` operation (Metal's `float` with fast math off and contraction off; AIL's `f32` on the
CPU), `exp` is `exp32` (std.gpu.26), a dot is the 16-lane order of std.tensor.5 with each product and sum rounded to `f32`
(`dot32`), the sums of a row's terms, an attention head's weights and an RMSNorm (mode 1) are trees (`std.gpu.43`), the other sums are added in order. A buffer holds 4 bytes a number (`Buffer.write_f32`, `read_f32`). `Ops32` has
`rms`, `rope`, `add`, `swiglu`, `kv_append`, `attn_fast`, `argmax` and `fold` with the meanings of their `Ops` namesakes,
constants as `f32` (`decode.f32_bits(x)`), and `rope_kv`, `rope` on the keys and `kv_append` in one dispatch. The exact profile stays: a
program picks one by opening `Ops` or `Ops32`. A fused kernel of another module takes the profile's expressions from
`tools/gpu/msl/fold32.h` (`OPS32_FOLD_MSL`): `fold32_term` is the term a group adds to its row, `rms32_k` the factor of an
RMSNorm, `e32_scale` and `e32_halve16` the helpers, so a kernel that folds or normalises in registers gives the bits of the
separate ops. *(ADR 1369)*

**std.gpu.26** — `decode.exp32(x f32) f32` and `decode.dot32(xs, ys) f32` are the CPU definitions the f32 kernels equal bit for
bit. `exp32` is 0 below -87, infinity from 88 on, NaN for NaN, otherwise Cephes' `expf` with explicit operations (within about 2
units of the last place of the true value); `dot32` adds product `i` to partial sum `i % 16` for the first `16 * (n / 16)`, halves
the sums (8, 4, then `(s0 + s2) + (s1 + s3)`) and adds the other products in order, every step rounded to `f32`.
`List[f32].dot` is not `dot32`: it adds in `float`. *(ADR 1369)*

```ail rules=std.gpu.25,std.gpu.26 norun
use std.gpu
use std.gpu.decode

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print(decode.exp32(1.0.to_f32()))
        return
    ops := decode.open32(dev)?
    x := dev.buffer(4 * 4)?
    w := dev.buffer(4 * 4)?
    y := dev.buffer(4 * 4)?
    x.write_f32([1.0, 2.0, 3.0, 4.0])
    w.write_f32([1.0, 1.0, 1.0, 1.0])
    dev.run_all([ops.rms(x, w, y, 4, 0.000001.to_f32(), 0)])?
    print(y.read_f32(4))
```

**std.gpu.27** — `layer.open_prefill(dev)` *(experimental)* compiles the token-batched kernels of prefill, the f32 profile's ops with a
token dimension. A batch is `ntok` prompt tokens at positions `pos0 .. pos0 + ntok - 1`, held token-major (`x[t * n + j]`), and
token `t` of a batch gets, in every op, exactly the bits the one-token f32 op gives that token at position `pos0 + t`: the
kernels add a token to the grid and to the offsets and change no operation. A cache a batch fills is therefore equal to the
cache the decode step fills when it is run on the same tokens one at a time. `Prefill32.rms(x, w, y, n, eps_bits, mode, base,
ntok)` is `Ops32.rms` of tokens `base .. base + ntok - 1`, in and out at the token's row. *(ADR 1370)*

**std.gpu.28** — `Prefill32.pack(x, xt, sx, xs, cx, cols, group, ntok, tok0, planes, mid)` packs rows `tok0 ..` of `x` for one product of
`planes * ntok` lanes of the integer kernel (`block_u4i8` on the device, `tw = planes * ntok`): the expressions of
`Kernels32.pack` (`planes` 3) or of `planes` 1 of std.gpu.21 (one digit from -127 to 127, the scale the group's largest
magnitude over 127). The digits of token `t`, plane `p`, are lane `p * ntok + t` (plane-major), 4 inputs a lane word as in
the one-token layout; `sx` and `xs` hold `cols / group` numbers a token, token-major. With `planes` 1 it also writes `cx` (`cols / group` a token) as std.gpu.44 gives it; with 3, `cx` is not written. *(ADR 1370, ADR 1427)*

**std.gpu.29** — `Prefill32.fold(sums, sc, bi, sx, xs, cx, bias, out, groups, ntok, rows, hasb, sfmt, planes, mid)` is `Ops32.fold` mode 0 (with `planes` 1, mode 1 with `cx` of std.gpu.44) for
the sums of such a product, the groups added in order from 0.0, then the bias (`hasb` 1) as `Ops32.add` adds it; `out[t * rows + row]`.
The weights are read once for all `ntok` tokens, which is what prefill gains over decoding the tokens one at a time. *(ADR 1370)*

**std.gpu.30** — `Prefill32.rope(v, cs, sn, hd, stride, heads, ntok)` rotates the first `heads` heads of each row of `stride`
numbers (the q and k heads of a stacked product) with the cosines and sines of row `t` of `cs` and `sn` (`hd / 2` numbers a
token): `Ops32.rope` per token. *(ADR 1370)*

**std.gpu.31** — `Prefill32.kv_append(qkv, kc, vc, pos0, w, off, stride, ntok)` writes the keys (`qkv[t * stride + off ..]`) and values
(`w` numbers later) of the batch as halves at positions `pos0 + t` of the position-major caches: `Kernels32.kv_append_at` per token. *(ADR 1370)*

**std.gpu.32** — `Prefill32.attn(q, kc, vc, scratch, out, pos0, ntok, nh, nkv, hd, qstride, scale_bits)` returns
the four jobs of causal attention (scores, softmax, blocks, sums) of the ops of `Ops32.attn_fast`, token `t` attending
positions `0 .. pos0 + t` of the caches (its own included, so the keys and values of the batch are appended first). The
scratch holds `ntok * nh * (maxn + hd * nb)` floats with `maxn = pos0 + ntok` and `nb = (maxn + 15) / 16`; the sums are
`out[t * nh * hd ..]`. The grids are sized for `maxn` and the threads past a token's length do nothing. *(ADR 1370)*

**std.gpu.33** — The first job of `Prefill32.attn` gives the scores: for each token, head and position it attends, the dot
of the query with the cached key, times `scale_bits` read as an f32, as `Ops32.attn_fast` computes them. *(ADR 1370)*

**std.gpu.34** — The second job of `Prefill32.attn` is the softmax of each token's and head's scores over the positions it
attends; the third combines the values in blocks of 16 positions, as `Ops32.attn_fast` does. *(ADR 1370)*

**std.gpu.35** — The fourth job of `Prefill32.attn` sums the blocks of each token and head into `out`, in the order of
`Ops32.attn_fast`, so the result is bit-equal to decoding the tokens one at a time. *(ADR 1370)*

**std.gpu.36** — `Prefill32.swiglu(gu, out, n, ntok)` is `Kernels32.swiglu_at` for each token of the stacked gate and up product
(`2 * n` numbers a token). *(ADR 1370)*

```ail rules=std.gpu.27,std.gpu.28,std.gpu.29,std.gpu.30,std.gpu.31,std.gpu.32,std.gpu.33,std.gpu.34,std.gpu.35,std.gpu.36 norun
use std.gpu
use std.gpu.decode
use std.gpu.layer

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no device")
        return
    pf := layer.open_prefill(dev)?
    x := dev.buffer(4 * 4 * 64)?
    w := dev.buffer(4 * 64)?
    y := dev.buffer(4 * 4 * 64)?
    x.write_f32([0.5 for _i in 0..4 * 64])
    w.write_f32([1.0 for _i in 0..64])
    dev.run_all([pf.rms(x, w, y, 64, decode.f32_bits(0.000001.to_f32()), 0, 0, 4)])?
    print(y.read_f32(4))
```

**std.gpu.37** — The fused kernels of `std.gpu.quant` (`fused_u4i8_job`, `fused_q_job`, `fused_q4_k_job`, *experimental*) give, for each (row, lane), the `f32` that `Ops32.fold` (std.gpu.25) gives for the integer sums of the matching block kernel (`block_u4i8`, `block_q4_0`, `block_q8_0`, `block_q4_k`), bit for bit, and write one `f32` per output with no integer sums in memory. Group terms are added in group order from `0.0f` (ADR 1371).

**std.gpu.38** — A fused job needs `rows >= 0`, `groups >= 1`, `r0 >= 0`, `lanes` one of 1, 4, 8, 16, a mode valid for its format (u4i8: 0 and 1; Q4_0 and Q8_0: 2 and 3) and, for u4i8, `rb` and `gb` multiples of 16; otherwise the call traps with the rule ID.

**std.gpu.40** — `gpu.offload([f(..) par for r in 0..n])` and `gpu.offload_int(..)` *(experimental)* mark one parallel comprehension as offloadable; the call returns its argument (a `List[float]`, or a `List[int]` for `offload_int`). A marked comprehension is offloaded under the conditions of std.gpu.6 and falls back to the CPU loop in the same cases; the result type the call names (`float` for `offload`, `int` for `offload_int`) must be the type `f` returns, else the comprehension is not offloaded. *(ADR 1386, kksimp/ail#1802)*

**std.gpu.41** — A build with `--accel=marked` (`AIL_ACCEL=marked`) offloads only a comprehension that is the argument of `gpu.offload`, `gpu.offload_int` or `gpu.vec`; every other comprehension runs on the CPU as written, so one process holds an exact CPU path and a GPU path. `--accel` offloads every eligible comprehension as std.gpu.6 says. A marked comprehension that the compiler does not offload (a function outside the kernel subset, a range that is not `0..n`, an argument that is not a name, a field or a number, and so on) gives a warning `warning[std.gpu.41]` at build and at run that names the reason, and runs on the CPU as written. Without either flag, and under `--deny accel` or `--deterministic`, nothing is offloaded. *(ADR 1386, ADR 1322)*

```ail rules=std.gpu.40,std.gpu.41 norun
use std.gpu

fn dot(w List[float], x List[float], r int) float
    mut acc := 0.0
    for c in 0..x.len()
        acc += w[r * x.len() + c] * x[c]
    acc

fn draft(w List[float], x List[float], rows int) List[float]
    gpu.offload([dot(w, x, r) par for r in 0..rows])   # the GPU under --accel=marked

fn exact(w List[float], x List[float], rows int) List[float]
    [dot(w, x, r) par for r in 0..rows]                # always the CPU under --accel=marked

fn main()
    w := [1.0, 2.0, 3.0, 4.0]
    x := [1.0, 1.0]
    print(draft(w, x, 2) == exact(w, x, 2))    # true
```

**std.gpu.42** — *(experimental)* The tree sum of the `f32` profile (`std.gpu.25`). The sum of terms `t[0..n)` (a row's group terms, the weights of one attention
head, the squares of an RMSNorm) is the one element left after padding to `P` terms, `P` the smallest power of two that is at least `n` and at least 4 (so a sum
of fewer than four terms is still a tree of two levels), with `+0.0f` for `t[i]`, `n <= i < P`, and then, level by level, replacing the terms by the sums of adjacent pairs
`t[2i] + t[2i + 1]`, each one correctly rounded `f32` addition, never fused (`0.0f` for `n = 0`; an `n` of 0 has `P` = 4). `f32` addition is
commutative, so a device that adds pairs with a butterfly gives the same bits as a CPU that keeps partial sums in registers. The
CPU kernel `rows_u4i8_f32` (`type.bytes.50`) sums a row's groups so, and so does the device (`std.gpu.43`). *(ADR 1417)*

**std.gpu.43** — *(experimental)* The f32 profile's device kernels sum as the tree of `std.gpu.42` (amending `std.gpu.25`: the sums
it said were added in order). A row's group terms (the folds of integer sums, fused or not, and the prefill and K-quant folds),
the attention weights of a head (`attn_softmax_f32`, `attn_softmax16_f32` and the token-batched softmax) and the sum of squares
of an RMSNorm in mode 1 are each one tree over their terms in order, whatever the layout of the threads; mode 0 of `rms` is still
the in-order sum, and `dot32`, the attention's weighted sum and the packing's sums keep their orders. Mode 1 of `rms` was the
16-lane order before. `fold32.h` has the helpers `e32_tree` (terms in threadgroup memory), `e32_tree_dev` and `e32_tree_tg`
(terms in device or threadgroup memory, any length), `E32Acc` (a thread adding terms as it makes them) and `rms32_k`, all one bit
pattern; `decode.tree32(xs List[f32]) f32` is the CPU definition, the same padding and pairs, which a program and the cloud replay
(`tools/gpu/layer/replay.cpp`) check the device kernels against. *(ADR 1419)*

**std.gpu.44** — *(experimental)* The one-digit packing of the f32 profile has the rounding correction of 8-bit activations. With
`planes` 1 the three packing jobs of `std.gpu.21` (`rms_pack`, `swiglu_pack`, `attn_sum_pack`) write, besides the digits, `sx[g]` (the
group's largest magnitude over 127, or 1.0) and `xs[g]` (the inputs' sum in order), `cx[g] = mid * (xs[g] - sx[g] * float(d))` with `d`
the integer sum of the group's digits and `mid` the middle weight (7.5 for 4-bit MLX; an `f32` argument), each operation one `f32`
operation. What rounding took from the group is `sum(x) - sx * d`; the correction gives it back at the middle weight, so a
product's term in mode 1 of `fold32_term`, `s * (sx * v + cx) + b * xs`, is the 4-bit product of the unrounded inputs but for
each input's rounding error times its weight's distance from the middle. With `planes` 3 `cx` is not written and `mid` not read.
The one-digit mode is opt-in; three digits stay the exact one. The batched prefill packing (`pack_tok`) writes it too and its fold uses it. *(ADR 1427)*

## The on-device decoder (`std.gpu.token`)

**std.gpu.45** — *(experimental)* `token.upload_qmat(dev, cols, parts)` makes a `QMat` of `cols` columns from `QPart`s stacked
row after row (the q, k and v of a layer; the gate and up): the packed 4-bit weights (`cols / 2` bytes a row), the scales and
the biases of the groups (`rows * cols / group` two-byte numbers each, half precision or bfloat16 as the model's `sfmt` says), and
the bias of the output where any part has one (a part without one adds zero). `token.upload_f32(dev, xs)` is a buffer of `f32`
numbers (the norm weights). The bytes are copied once, at upload. *(ADR 1438)*

**std.gpu.46** — *(experimental)* `token.open_decoder(dev, cfg, layers, lnf, head)` compiles the kernels of the f32 profile and
makes the key and value caches (`cfg.maxn` positions of half-precision numbers a layer) and the scratch of a model of
`cfg.layers` layers; `cfg.dim` and `cfg.ffn` are multiples of `cfg.group`, `cfg.hd` of 4, `cfg.planes` is 1 or 3.
`Decoder.step(x, pos)` writes the `dim` numbers `x` (the embedded input) and the rotation tables of `pos`, runs every layer, the
final norm, the head and the argmax with one `Device.run_all` (one command buffer, one wait) and reads back four bytes: the
chosen token. Positions are fed in order from 0; the caches hold what the earlier calls wrote. The rotation of position `pos`
turns pair `i` by `pos * f(i)`: `f` is `cfg.freqs` when it is not empty (`cfg.hd / 2` numbers, such as Llama 3's `rope_freqs`
or YaRN's; `cfg.theta` is then unused), else `1 / cfg.theta^(2 i / cfg.hd)`. The prompt pass (`Prefiller`, std.gpu.51) uses the same
frequencies. With `cfg.pairs` the numbers of a q or k head that turn together are `2 i` and `2 i + 1`, the row order of GGUF
files of the Llama family, else `i` and `i + cfg.hd / 2`, so either kind of file is multiplied from its own pages.
`Decoder.grow(maxn, keep)` makes the caches hold `maxn` positions, more than before, and keeps what the first `keep` hold; the
steps and passes after it give the numbers of a decoder opened with `maxn`. It makes one buffer at a time and gives the old one
back, and after a `GpuError` the decoder is good for the positions it had. Copies of the decoder made before it are not used
afterwards (`Prefiller.grow`, std.gpu.51, grows both). `Decoder.only(ls)` is the decoder of the layers `ls` alone with the same
norm and head, over the same buffers: it checks a model's kernels at the cost of a few layers. *(ADR 1438, ADR 1913)*

**std.gpu.47** — *(experimental)* The products of a token are the fused product of `Kernels32.product` (std.gpu.21, std.gpu.37)
in the layout measured best on the M2 (ADR 1369): 4 threads a row and 8 rows a threadgroup for a row of at most 32 groups; a longer
row (groups of 32 or 64 columns) runs as `k32.product_simd(bufs, rows, groups, mode, rb, gb, s, sg, res, has_res)`, the same
product with one SIMD group a row, 2 lanes a group and the tree of std.gpu.42 by SIMD shuffles (no threadgroup memory, the same
bits). Either reads the scales and biases in the model's format (`cfg.sfmt`). The output projection
and the down projection add the residual in the same job. *(ADR 1438)*

**std.gpu.48** — *(experimental)* `Decoder.read_logits()` reads the `vocab` logits of the last `step` as `f32` values; a program
that only wants the token never reads them. *(ADR 1438)*

**std.gpu.49** — *(experimental)* A token's numbers are those of the f32 profile in its fused form: RMSNorm in mode 1 (std.gpu.43),
the weights of the attention by `attn_softmax16`, device trees for every row sum (std.gpu.43), and with `planes` 1 the one-digit
packing with its correction (std.gpu.44). The CPU reference is `tlayer_cpu` of tools/gpu/layer/layer.ail, with which
`tools/gpu/layer/run.sh decoder` compares the logits and token of every position of a small model, bit for bit, on Metal. *(ADR 1438)*

**std.gpu.50** — *(experimental)* `Device.run_chunks(chunks)` is `Device.run_all` over `chunks` (a list of job lists) in order, each
chunk its own command buffer committed as soon as it is encoded, so the device runs a chunk while the CPU encodes the next. A
dispatch sees what every earlier one wrote, across chunks, as in one buffer; the call waits for the last chunk and reports the
first failure. On Vulkan each chunk is its own queue submission, waited before the next is submitted, so a run that takes
longer than Windows allows one submission (about 2 s, after which it resets the driver) finishes where no chunk does. A run
whose last run with the same kernels and thread counts, chunk by chunk, took under 0.2 s is submitted as one, since a
submission of its own costs about 60 us a chunk; a first run is always split. `Device.run_chunks_with(chunks, opts)` is the same with an encoding of `opts` (bit flags, 0 that of `run_chunks`):
`gpu.ENC_SPIN` waits for the last chunk by reading its status in a loop, the earlier ones as before; `gpu.ENC_CONCURRENT` (Metal)
puts a barrier between the jobs of a chunk in place of the serial order, but none before a job with `Job.beside`, which may then
run beside the job before it and the ones that one may run beside: the program marks only a job that reads nothing they write and
writes nothing they read or write (without `ENC_CONCURRENT`, and on the other devices, `beside` has no effect); `gpu.ENC_NO_BARRIER` and
`gpu.ENC_UNRETAINED` are for measuring only (`ENC_NO_BARRIER` leaves the numbers undefined). `Buffer.from(at)` is the buffer from
byte `at` (a multiple of 256) on, for a job to bind.
`Decoder.step` (std.gpu.46) runs a token as one chunk for the first layer, then one for every nine (the last also has the head
and the argmax), spins on the last, and, with half-precision activations and `maxn` a multiple of 64, sums the attention with
128-bit loads in the same order and finds the largest logit with 1024 threads (the same token for finite logits), and below
position 2048 runs a head's attention in one job (the sums in the GPU's own order, as the products of the float mode) and the
products in the stream form (std.gpu.52); there, with Metal, a token is one command buffer whose jobs read the position from a
buffer, and after committing it `step` encodes the next token's buffer while the device runs (`token.STEP_AHEAD`, the same bits;
the next call with the same options writes its inputs and commits that buffer at once). `Device.prepare(chunks, opts)` encodes
chunks without committing them (a `Prepared`), `Device.commit_prepared(p)` commits them and `Device.wait_prepared(p, opts)` waits
as `run_chunks_with` does (`Device.submit_chunks(chunks, opts)` commits each chunk as it is encoded, as `run_chunks_with`, and
returns the `Prepared` without waiting; on CUDA it launches the jobs and returns, and `wait_prepared` waits for them; on Vulkan
it runs them as `run_chunks_with` does and waits before returning; until `wait_prepared` the program writes no buffer the jobs read and runs nothing else on the device); after it `Device.prepared_ns(p)` is their device time in nanoseconds, the last buffer's end minus
the first's start (0 when the device reports none). `Decoder.step_with(x, pos, opts)` takes the options of `token.STEP_*` and `gpu.ENC_*`,
0 for two layers a chunk waited as before, and every option but `ENC_NO_BARRIER` gives the bits of every other. On the M2 a
token of 28 layers took 33.0 ms in chunks of 12 to 24 dispatches and 38.5 ms in one buffer, one digit, the same bits; with half
activations 14.43 ms in chunks of two layers, 13.90 ms with big chunks and the spin, 12.98 ms with the one-job attention, and
11.64 ms with the stream products, 11.23 ms encoding ahead, and 10.90 ms with `step`'s default, whose attention also takes
the short-run shape (`token.STEP_ATTN2`: the scores a SIMD group a position, the values in `half4` loads; at position 1023
11.92 ms against 13.58). From position `token.STEP_SPLIT_FROM` (640) `step` adds `token.STEP_ATTN3`: a head's attention split
over 16 threadgroups, each a sixteenth of the positions (every sixteenth), then one job adding their parts (`attn_split_h`,
`attn_merge_h`; the sums in another order, within the float mode's error); on the M2 11.24 ms against 11.52 at position 1023,
11.75 against 12.72 at 2000, and 0.2 to 0.3 ms more below 256. With Metal in the float modes (std.gpu.52) `step` instead takes
`token.STEP_DEC` from position `token.STEP_DEC_FROM` (1024; `AIL_GPU_DEC_ATTN=N` from position N, 0 never): flash decoding
(`attn_dec`, `attn_dec_merge`, tools/gpu/msl/attndec.h, ideas from MLX's `sdpa_vector_2pass`), a threadgroup for each KV head and
part of the positions, its SIMD groups the head's query heads walking the same key and value rows (read from memory once for
the group) with an online softmax, the parts in use growing with the positions (at least 16 rows a row group, at most 32
parts), then one job adding them; it reads the number of positions from the position buffer, so with half activations a token
stays one buffer encoded ahead at any position, past 2048 too (the sums in another order, within the float mode's error).
Where the head dimension is 8 to 128 and a KV head has at most 8 query heads the parts are `attn_decm`'s: a SIMD group is one part
for all of a KV head's query heads and multiplies 8 x 8 blocks, so it reads each key and value once, 4 parts a threadgroup, at
least 4 blocks a part; an M2 wrote a 1.5B Q4_K_M's tokens 5% faster at position 1,100 and 12% at 4,000 than with `attn_dec`.
`AIL_GPU_DEC_SHAPE="NC NSG U MINR"` sets `attn_dec` and its most parts, SIMD groups a query head, rows loaded at a time and fewest
rows a row group, for tuning, with a fifth word `mat` `attn_decm` and its parts, parts a threadgroup, 1 or 2 loads at a time and
fewest blocks. tools/gpu/test_attndec.sh runs the kernels as C++ against a double-precision reference at 1 to 8000
positions. *(ADR 1438, ADR 1456, ADR 1459, ADR 1460,
ADR 1462, ADR 1491, ADR 1678, ADR 1938)*

**std.gpu.51** — *(experimental)* `token.open_prefiller(decoder, nmax)` makes a `Prefiller` for batches of 1 to `nmax` (at most
`token.PREFILL_MAX`, 1024) tokens over a `Decoder`'s weights and caches. Its activations' buffers are made for `nmax` tokens; its
attention's scratch (in a half-activation model with no options the parts of the split attention alone, `sub * nh * (hd + 4) *
max(16, ceil(maxn / 256))` numbers), the integer products' sums and a tree pass's buffers for `nmax.min(token.PREFILL_SUB)` (64) tokens. In a pass
of more than `PREFILL_SUB` tokens in a float mode the products and the elementwise jobs take the whole batch and the attention runs
in sub-batches of `PREFILL_SUB` tokens (each bound at its first token with `Job.offs`), except std.gpu.55's one-job attention,
which takes the whole batch; with `all`, or in an integer mode, such a batch is run as passes of `PREFILL_SUB` tokens in order. A
tree pass has at most `PREFILL_SUB` tokens (else a trap). The float modes make no integer sums' buffer. The pipelines a
`Prefiller` makes when first used are shared by all its copies, so a caller that runs a copy does not make them again
(`AIL_GPU_PREFILL_PIPES=0`, for timing, makes them again at each `run`, `submit` and `run_tree`). `Prefiller.run(xs, pos0, all)` runs the embedded inputs `xs` (`dim` numbers each) at
positions `pos0 ..` through every layer with the batched kernels of std.gpu.27 to std.gpu.36 (the weights read once for all of
them, the integer product with `planes * ntok` lanes), writes the caches as `Decoder.step` would, and returns the chosen token
after the last one, or with `all` after each (to check a draft). The numbers at each position are those of `step`: RMSNorm in
mode 1, the same trees and packing (std.gpu.49), so a batch and the same tokens one at a time agree bit for bit.
With `all` and more than one token the head is batched too: the vocabulary is cut into slices of rows (`Prefiller.head_rows`, by
default as many as the sums' buffer holds, a multiple of 256), each slice's product reads its weights once for every token,
its logits are reduced to each token's first largest (`argmax_part_f32`), and `argmax_merge_f32` takes the first largest over
the slices, so no logits of the whole vocabulary are held and the head weights are read once a batch, not once a token. The
tokens are those of one-token heads (the first largest of the same logits). On Metal a pass is encoded with `gpu.ENC_CONCURRENT`,
the parts of one product (the formats of q, k and v, the tiles of 64 and of the rest) marked `beside`
(`AIL_GPU_PREFILL_BESIDE=0`: one after another), and a pass of more than 32 tokens in a float mode that chooses after the last
token alone runs the end of its last layer, after the attention, for the last 32 tokens only (`AIL_GPU_PREFILL_TAIL=0` for all, 1
on the other devices too): the same numbers. `Job.offs` binds a job's buffers at byte offsets
(multiples of 256), which the slices use for their scales.
`Prefiller.run_tree(xs, pos0, parents)` checks a tree of tokens in one pass: `parents[i]` is the batch index of token `i`'s
parent, below `i`, or -1 for a child of the token at `pos0 - 1` (else a trap). Token `i` is at position `pos0` plus its depth in
the tree (its RoPE angle), its keys and values go to cache slot `pos0 + i`, and it attends to the positions below `pos0` and the
slots of its ancestors and itself only (`attn_tree_tok`, past position 2048 `attn_split_tree_tok`); it returns the chosen token after each token. `Prefiller.tree_ok(pos0,
ntok)` says whether a batch can take the one-job attention of std.gpu.55, which a tree pass needs (else a trap).
`Prefiller.keep(pos0, path)` then moves the keys and values of the accepted branch (batch indices going up, each the parent of
the next, `path[k] >= k`) to slots `pos0 ..` (`kv_pick`, through buffers of its own), so the caches hold the branch as a run of
`step`s would; a path already in place costs nothing. A tree token's numbers are those of its branch run as a chain within the
float mode's error (the attention's sums are in another order).
`Prefiller.submit(xs, pos0)` is a pass of `run` with no final norm, head or argmax, and with nothing of the last layer past its
keys and values (nothing reads it): it writes the caches as `run` does and
chooses no token, for the batches of a prompt whose next token is not wanted. With Metal it returns once the pass is committed
(`Device.submit_chunks`), so the caller prepares the next batch while the device runs; the pass's inputs (the embedded rows and
the rotation tables) are in two sets of buffers used in turn, and a pass first waits for the pass submitted two before it.
`Prefiller.grow(maxn, keep)` is `Decoder.grow` for the prefiller's decoder and its own scratch, after the passes submitted;
`Prefiller.dec` is then the decoder to step with. `Prefiller.widen(nmax)` makes the buffers
of a prefiller opened for `PREFILL_SUB` tokens or more, of a model without experts, hold batches of up to `nmax`; the numbers of a pass do not change. `Prefiller.finish()` waits for every submitted pass and reports the first failure; `run`, `run_tree` and `keep` wait for them
too, and the device runs the passes in the order given. On CUDA and Vulkan `submit` waits for its pass. A batch of more than 8
tokens is cut into command buffers of two layers (`AIL_GPU_PREFILL_CHUNK=N` layers, for timing). tests/cases/std_gpu_token.ail checks a tree's tokens against its
branches as chains, a step after `keep` against the step after the chain, and the token after passes that were submitted
against the same passes run; tests/cases/std_gpu_token_grow.ail checks grown caches, `pairs` and `Decoder.only`. *(ADR 1438,
ADR 1487, ADR 1552, ADR 1913)*

**std.gpu.52** — *(experimental)* The fast float mode: `TokenCfg.planes` 0 makes `Decoder.step` run each 4-bit product with
`quant.gemv_u4f_job` (`tools/gpu/msl/gemv.h`), which dequantises the weights in registers (`scale * nibble + bias`, half or
bfloat16 scales as `sfmt`) and multiplies the `f32` activations with fused multiply-adds, a SIMD group of 32 threads making 4
rows with 128-bit weight loads and `simd_sum`; the norm, SwiGLU and attention sum write plain `f32` vectors (no packing). The
numbers are not those of the f32 profile or the CPU (the sums are in the GPU's order), the integer modes (`planes` 3 and 1)
stay the exact options, and a `Prefiller` of a float decoder packs one digit. `planes` -1 is the same mode with half-precision activations (a group of 64 only): `quant.gemv_u4h` with the producers `rms_h`, `swiglu_h` and `attn_sum_h`, half the activation reads; the products use the shape of each class that measured best. With half-precision activations
`Decoder.step` runs the products in the stream form (`token.STEP_STREAM`; `quant.gemv_s_pipeline(dev, lb, rps, nsg, ks)` and
`quant.gemv_s_job`, `tools/gpu/msl/gemvs.h`): a lane reads `lb` bytes (4, 8 or 16) of each of its `rps` rows at a time, the 32 lanes
a contiguous stretch of each row, and `ks` SIMD groups of a threadgroup of `nsg` split the same rows and add their sums in
threadgroup memory, so each thread makes a short run of loads. Its sums are in another order than `gemv_u4h`'s: on the 1.5B
shape the logits differ by at most 3.1e-4 of the largest, with the same token. *(ADR 1448, ADR 1459)*

```ail rules=std.gpu.45,std.gpu.46,std.gpu.47,std.gpu.48,std.gpu.49,std.gpu.50,std.gpu.51,std.gpu.52 norun
use std.gpu
use std.gpu.token

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no device")
        return
    cfg := token.TokenCfg(
        dim: 64,
        nh: 2,
        nkv: 1,
        hd: 32,
        ffn: 128,
        layers: 1,
        vocab: 100,
        group: 32,
        maxn: 16,
        planes: 3,
        sfmt: 0,
        eps: 0.000001,
        theta: 10000.0,
        mid: 7.5,
    )
    part := |rows int, cols int, bias bool| token.QPart(
        rows: rows,
        w: bytes.from_list([(i * 37 % 256).to_u8() for i in 0..rows * cols / 2]),
        sc: bytes.from_list([if i % 2 == 1 then 0x20.to_u8() else 0.to_u8() for i in 0..rows * cols / 32 * 2]),
        bi: bytes.from_list([0.to_u8() for _i in 0..rows * cols / 32 * 2]),
        bias: if bias then [0.0 for _r in 0..rows] else [],
    )
    qm := |rows int, cols int, bias bool| token.upload_qmat(dev, cols, [part(rows, cols, bias)])
    layer := token.TokenLayer(
        qkv: qm(128, 64, true)?,
        o: qm(64, 64, false)?,
        gu: qm(256, 64, false)?,
        down: qm(64, 128, false)?,
        ln1: token.upload_f32(dev, [1.0 for _i in 0..64])?,
        ln2: token.upload_f32(dev, [1.0 for _i in 0..64])?,
    )
    d := token.open_decoder(dev, cfg, [layer], token.upload_f32(dev, [1.0 for _i in 0..64])?, qm(100, 64, false)?)?
    t := d.step([0.5 for _i in 0..64], 0)?
    n := d.read_logits()?.len()
    print("{t} {n}")
```

**std.gpu.53** — *(experimental)* `use std.gpu.kquant`: `kquant.open(dev)?` compiles float products of GGUF Q4_K and Q6_K matrices
by one vector (Metal, and Vulkan and CUDA as std.gpu.61 translates them). `kq.q4_k(w, x, half_x, res, has_res, out, rows, cols)` and `kq.q6_k(...)` return a `Job` that
writes `out[r] = res[r] + sum_c W[r][c] * x[c]` (`res` only with `has_res`) for the `rows` rows of the matrix `w` as the file
stores it (row after row of 144-byte Q4_K or 210-byte Q6_K blocks of 256 columns; `cols` a multiple of 256) and the `cols`
activations in `x`, `f32`, or half precision with `half_x`. A lane dequantises its part of a block in registers (Q4_K: a 32-byte chunk, two
sub-blocks' 6-bit scales and mins taken from the header words; Q6_K: four sub-blocks) and adds the products with fused
multiply-adds; `simd_sum` makes the row. The sums are in the device's order, so there is no bit promise: a row agrees with the
product of the format's dequantised weights to `f32` rounding (relative `1e-5` of the sum of magnitudes), which
tests/cases/std_gpu_kquant.ail and `tools/gpu/test_msl.sh` check. On the M2, alone and with half activations, a 151936 x 1536
Q4_K matrix takes 1.51 ms (87 GB/s) and in Q6_K 2.37 ms (81 GB/s). `kq.q4_k_at(..., obase)` and `kq.q6_k_at` write row `r` to
`out[obase + r]` and add `res[obase + r]`, so the parts of a stacked matrix can each be in its own format. In `std.gpu.token`,
`token.upload_kmat(dev, cols, parts)` makes a `QMat` of `KPart`s (`fmt` 4, 6 or one below, `rows`, the blocks, a bias) that `Decoder.step`
multiplies with these products, one job a part, in the float modes only (`planes` 0 or -1; `open_decoder` fails otherwise);
`Decoder.profile` names a matrix's later parts `qkv.1`, `qkv.2`, ....
The other GGUF formats have plainer products: `kq.with_formats(dev, fmts)?` adds their kernels and `kq.block_at(fmt, w, x,
half_x, res, has_res, out, rows, cols, obase, ntok, ostride)` multiplies by `ntok` vectors of `cols` activations one after
another, writing row `r` of vector `t` to `out[t * ostride + obase + r]`; `fmt` is 2 (Q2_K), 3 (Q3_K), 5 (Q5_K), 8 (Q8_0), 16
(F16), 17 (BF16), 32 (F32), 40 (Q4_0), 41 (Q4_1), 48 (MXFP4), 50 (Q5_0) or 51 (Q5_1), and `kquant.row_bytes(fmt, cols)` is a row's bytes, 0
where `cols` is not whole blocks (256 weights of a K-quant, 32 of the others). One thread makes a row for up to 8 vectors, with
the same bound on the sums (tests/cases/std_gpu_blocks.ail). A `KPart` takes any of these formats, in `Decoder.step` and in a
`Prefiller`. tests/cases/std_gpu_token_kq.ail checks a token against the same weights in MLX's format. With half activations the products take
the stream form (`tools/gpu/msl/gemvk.h`, GEMVKS): a long row is split over two SIMD groups that add their sums in threadgroup
memory, a matrix of up to 4,096 rows takes one row a SIMD group, and the head eight; the same bound on the sums. At the 7B shapes
(3,584 columns) only rows over 4,096 columns are split; a Q4_K matrix of more rows than twice its columns (gate and up) takes eight
rows a SIMD group, and the others four (`gemv_q4kq32`). Cold on the M2:
the Q6_K head 77.2 to 83.0 GB/s, gate and up 68.4 to 74.6, the Q4_K down product 67.9 to 75.9, the Q6_K one 75.4 to 79.8, q, k and
v 44.4 to 54.3.
On Metal one vector's product of a matrix in Q8_0, Q4_0, Q4_1, Q5_0, Q5_1, Q2_K, Q3_K, Q5_K or MXFP4 takes the same shape
(`tools/gpu/msl/gemvb.h`: a SIMD group for 1, 2 or 4 rows, a lane for a part of each block, `simd_sum` for a row, a long row
over several SIMD groups), and `q4_k_at` and `q6_k_at` take it with `f32` inputs too. The bound on the sums is the one above. F16,
BF16 and F32, more than one vector, Vulkan and CUDA keep the one-thread kernels. `AIL_GPU_KQ_LANES=0` turns it off;
`AIL_GPU_KQ_LANES="RPS Q KS NSG/RPS Q KS NSG"` sets rows a SIMD group, weights a step, SIMD groups a row and SIMD groups a
threadgroup, for rows of up to 2,048 weights and for longer ones (tools/gpu/kbench/blanes.ail times them). *(ADR 1455, ADR 1461)*

```ail rules=std.gpu.53 norun
use std.gpu
use std.gpu.kquant

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no device")
        return
    kq := kquant.open(dev)?
    w := dev.upload(bytes.from_list([0.to_u8() for _i in 0..4 * 144]))?
    x := dev.buffer(4 * 256)?
    x.write_f32([1.0 for _i in 0..256])
    out := dev.buffer(4 * 4)?
    dev.run_all([kq.q4_k(w, x, false, out, false, out, 4, 256)])?
    print(out.read_f32(4))
```

**std.gpu.54** — *(experimental)* Weights from a mapped file with no `bytes` copies. `dev.upload(data)` copies `data` into
the new buffer with one `memmove`; a copy of more than 64 MB to a card's own memory reads each part's pages on every core
first, so a mapped file's page faults do not hold up the bus (not a part a slow disk has yet to give: that is read in order; `AIL_GPU_AHEAD=0` leaves it all out). `dev.upload_range(data, off, n)` is a buffer holding the `n` bytes of `data` from `off`,
copied the same way, and `buf.put_range(at, data, off, n)` copies them into `buf` at byte `at`; a range outside `data` or a
copy past the end of `buf` traps. `dev.map_range(view, off, n)` is a buffer over the same bytes: where `view` is a whole
`fs.map` or `fs.map_shared` view (std.fs.36, std.fs.56), the device is Metal and `off` is a multiple of 16, it is the
file's own pages (`newBufferWithBytesNoCopy` over the whole pages around the range), with no copy, and a kernel sees the
range's first byte as the buffer's start (a job's offsets add to it); anything else is `upload_range` (with `AIL_GPU_MAP_REPORT=1` a line on stderr says which ranges were mapped and why the
others were copied, and one says each stacked matrix copied). Such a buffer is
read-only for kernels, and the view must outlive it. In `std.gpu.token`, a `Span` is a range of a mapped file (`off`,
`len`); `token.upload_qmat_at(dev, view, cols, parts)` takes `QSpan`s (`rows`, `w`, `sc`, `bi` as spans, a `bias`) and
`token.upload_kmat_at(dev, view, cols, parts)` takes `KSpan`s (`fmt`, `rows`, `w`, `bias`), and both make the `QMat` of
`upload_qmat` and `upload_kmat`. A matrix of one MLX part is three `map_range` buffers; the parts of a stacked MLX matrix
(q, k and v; gate and up) are copied once from the file into one buffer. K-quant parts are `map_range` buffers, one a
part, except that adjacent parts of one format that are adjacent in the file share one range and one job.
`token.upload_qmat_parts_at(dev, view, cols, parts)` keeps a stacked MLX matrix's parts apart: each part is its own three
`map_range` buffers (`QMat.mparts`, `MBuf`s of `rows`, `w`, `sc`, `bi`), and the decoder and prefiller run one product a
part, each writing its rows at the part's offset in the output; every part but the last has a multiple of 64 rows (else a
trap), and one part is `upload_qmat_at`. The decoder takes this form only in the float modes with groups of a multiple of 32 (else a trap).
tests/cases/std_gpu_map.ail checks the bytes, a kernel over a mapped range that does not start on a page, and the matrices
against `upload_qmat` and `upload_kmat`. *(ADR 1465)*

```ail rules=std.gpu.54 norun
use std.gpu
use std.gpu.token

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no device")
        return
    view := fs.map("model.safetensors") else
        print("no file")
        return
    m := token.upload_qmat_at(dev, view, 1536, [
        token.QSpan(
            rows: 1536,
            w: token.Span(off: 4096, len: 1536 * 768),
            sc: token.Span(off: 1183744, len: 1536 * 24 * 2),
            bi: token.Span(off: 1257472, len: 1536 * 24 * 2),
            bias: [],
        ),
    ])?
    print(m.rows)
```

**std.gpu.55** — *(experimental)* The float batched product of prefill. `quant.gemm_f_pipeline(dev, bt, halfw, halfx)` (`bt` 8,
16, 32 or 64 tokens a tile; any other traps) and `quant.gemm_f_job(p, w, sc, bi, x, bias, out, rows, cols, ntok, group, sfmt, hasb, bt,
offs)` make `out[t * rows + row]`, the product of `rows` rows of an MLX 4-bit matrix (`cols` columns, `group` a multiple of 32)
by token `t` of the `ntok` tokens of `x` (f32, token-major), plus `bias[row]` where `hasb`; `offs` are the buffers' byte offsets
as `Job.offs`. A threadgroup dequantises a tile of 64 rows once into threadgroup memory and multiplies it by `bt` tokens with
SIMD-group matrices; with `halfw` the dequantised weights are rounded to half precision, with `halfx` the activations' tile
too. `quant.gemm_f_pipeline_shape(dev, bt, br, bk, halfw, halfx)` and `gemm_f_job_shape(..., bt, br, offs)` take tiles of `br`
rows and steps of `bk` columns: 64 x 32 as `gemm_f_pipeline`, or 32 x 128 (`cols` a multiple of 128) for 8 or 16 tokens; any
other shape traps. A threadgroup `tg` makes row tile `tg % nrt` of token tile `tg / nrt`; `AIL_GPU_GEMM_ORDER=N` (1 to 64,
`quant.gemm_order()`) orders the tiles in panels of `N` row tiles instead, each panel's tiles for every token tile in turn (the
same numbers). `quant.gemm_f_pipeline_threads(dev, bt, br, bk, nthr, halfw, halfx)` and `gemm_f_job_threads(..., bt, br, nthr, ostride, obase, offs)` take 128 or, for a 64 x 32 tile of 16 or more tokens, 256 threads a threadgroup (the same sums in the same order; the `Prefiller` uses 256 for such tiles unless `AIL_GPU_GEMM_THREADS` is 128). `quant.gemv_t_pipeline(dev, ntok, rps)` and `gemv_t_job(..., hasb, rps, offs)` make the same product for a
batch of exactly `ntok` tokens (1 to 8) in the decode step's shape: `rps` rows (1, 2 or 4) a SIMD group, each weight read and
unpacked once for the batch, with no threadgroup memory. `quant.gemv_st_pipeline(dev, ntok, lb, rps, nsg, ks, mode)` and
`gemv_st_job(p, w, sc, bi, x, bias, out, res, rows, cols, sfmt, hasb, has_res, rps, nsg, ks, ostride, obase, offs)` are the same
product for groups of 64 in the stream form of the decode step's product (`lb` bytes a lane, `rps` rows a SIMD group, `nsg` SIMD
groups a threadgroup, `ks` of them splitting a row), plus `res` at the output's index where `has_res`; `mode` bit 1 makes each
weight once for the batch, bit 2 unrolls the small loops. The sums are in the GPU's order, within
`1e-5` of the sum of the terms' magnitudes of the exact product (`1e-3` with `halfw`, also on CUDA's tensor cores, std.gpu.61,
which round the activations to half precision too). In the float modes (`planes` 0 or -1, the
group a multiple of 32) a `Prefiller` runs its products this way: with groups of 64, `gemv_st` for batches of 1 to 4 tokens
(shape 4, 2, 8, 1; mode 2 at 4 tokens, else 1; the residual of `o` and `down` added in the product), else `gemv_t` for batches
of 1 or 2 tokens, a tile of 8 (32 x 128
where the columns allow) for batches of up to 8, of 16 up to 16, else 32, the weights in half precision with half-precision
activations; a batch of up to 8 tokens takes the decode step's larger command buffers, the last waited by spinning (std.gpu.50); the head of a batch in slices of rows into the logits' buffer. With
half-precision activations, positions below 2048 and `hd / 4` at most 32 and dividing 512, its attention is one job, a
threadgroup of 512 for each token and head (`attn_two_tok`, the shape of std.gpu.50's `STEP_ATTN2`); past 2048 it is two jobs in
the shape of std.gpu.50's `STEP_ATTN3` for each token and head, `nc` threadgroups of 256 a head each taking every `nc`th position,
then one adding their parts (`attn_split_tok`, `attn_merge_tok`; `nc` 16, or `ceil((pos0 + ntok) / 256)` past 4096), at any
`maxn`. Under the same conditions, with `hd` a multiple of 8 and the batch's last position rounded up to 8 inside the caches,
a batch that is not a tree pass takes the flash attention instead (`AIL_GPU_FLASH=0` keeps the jobs above):
`quant.attn_flash_pipeline(dev, hd, bk, nsg)` (`tools/gpu/msl/flash.h`; `hd` at most 128, `bk` 32 or 64 positions a block,
`nsg` 1 to 8 SIMD groups a threadgroup; any other traps) makes, for a SIMD group, one query head of 8 tokens, the keys and
values read once for the 8 in blocks of `bk` positions, the scores with SIMD-group matrices (f32 queries, half keys, f32
sums), an online softmax (the running largest score and sum in f32, the sums so far rescaled at each block) and the weights
times the values with SIMD-group matrices; where the batch has under 96 threadgroups (4 SIMD groups each) its positions are
split in up to `ceil((pos0 + ntok) / 512)` parts of whole blocks, added by `attn_merge_tok` (`AIL_GPU_FLASH_BK=64` and
`AIL_GPU_FLASH_PARTS=N` set the block and the parts). The order of its sums differs from `attn_two_tok`'s; against the exact
attention of the same f32 queries and half keys and values each output is within `2e-5` with correctly rounded `exp`
(tools/gpu/test_flash.sh runs the kernel as C++) and `1e-4` on a GPU (tests/cases/std_gpu_flash.ail, which also translates
it to SPIR-V and PTX on every host). On Metal, under the same conditions but the cache bound, the batch takes the MLX-shaped
flash attention instead, one job for the whole batch at any position (`AIL_GPU_FLASH_MX=0` keeps the flash attention above):
`quant.attn_flash_mx_pipeline(dev, hd, f)` (`tools/gpu/msl/flashmx.h`, an algorithm port of MLX's prefill attention; a
`GpuError` on a SPIR-V device; `quant.FlashMx`, set by `AIL_GPU_FLASH_MX="BK TR NSG [nopf] [qh] [kf] [qt]"`, unset `32 1 4 nopf` below `quant.FLASH_MX_LONG` (1024)
positions and `16 1 8 kf qt` (half queries) from there: blocks of 16, 32
or 64 positions, `tr` 1 or 2 fragments of 8 rows a SIMD group, `nsg` 2, 4 or 8 SIMD groups, the next block's
loads before this one's products unless `nopf`, half queries in registers with `qh`, the tiles' fragments loaded as float with
`kf`, the queries in threadgroup memory as half with `qt`; any other shape, or tiles past 32 KiB, traps) makes, for a threadgroup,
`8 * tr * nsg` rows of the (token, query head) pairs of one key head, token-major, the last tokens' threadgroups first: its
threads copy each block of keys and values (half) into threadgroup memory up to the threadgroup's last token's position (none
past it is read), the scores stay in the fragments (queries times `scale * log2(e)`), the online softmax works on each lane's
numbers of a fragment row with `exp2`, and the weights' fragments times the values are added to the sums; the parts, where the
batch has under 96 threadgroups, are those of the flash attention above. Each output is within `2e-5` of the exact attention
with correctly rounded `exp2` (tools/gpu/test_flashmx.sh runs the kernel as C++ in Apple's fragment layout), `1e-4` on a GPU
(tests/cases/std_gpu_flash_mx.ail; `2e-3` with `qh` or `qt`). With `FlashMx.win` (the word `win`) a job takes a ninth
constant, `win`: above 0, query token `t` (its index in the batch) attends only to positions `t - win` to `t + win`, besides
the causal limit; 0 is no window. Attention with no causal limit takes one part, `pos0` the key positions less 1 and `span` the key
positions. With one part a query with no position in its window gets zeros. The chosen tokens are those
of `Decoder.step` within the float mode's error. tests/cases/std_gpu_gemmf.ail checks the product for every tile, both weight
precisions, both shapes, `gemv_t`, partial tiles and slices at offsets; tests/cases/std_gpu_token.ail runs a batch in both
float modes, and `tools/gpu/layer/layer.ail decoder-bench` compares a batch of 32 with 32 steps and batches of 2, 4 and 8
with steps.
`quant.gemm_k_pipeline(dev, fmt, bt, halfw)` and `quant.gemm_k_job(p, w, x, bias, out, rows, cols, ntok, hasb, bt, ostride,
obase, offs)` are the same product of a GGUF K-quant or Q8_0 matrix in the file's blocks (`fmt` 4 Q4_K, 6 Q6_K, 8 Q8_0, `cols` a
multiple of 256), row `r` of token `t` written to `out[t * ostride + obase + r]` plus `bias[obase + r]`, so the parts of a stacked
matrix each write their rows; a `Prefiller` runs every K-quant matrix this way (std.gpu.53 no longer refuses one), except
with `AIL_GPU_KQ_SMALL` N a batch of up to N tokens (at most 8; 0, the default, never), which takes the decode step's
K-quant product with `f32` activations once a token, the bias added as its residual (kksimp/ail#2508).
tests/cases/std_gpu_token_kq.ail checks a batch of a K-quant model against the same batch of an MLX model with the same
weights; tests/cases/std_gpu_token_long.ail checks batches crossing positions 2048 and 4096 against `step` and a tree pass past
4096 against its chains. `quant.gemm_c_pipeline(dev, fmt, bt)` (`fmt` 0 MLX 4-bit, 4 Q4_K, 6 Q6_K; `bt` 32 or 64) is the same
tiled product with 16 x 16 cooperative matrices (std.gpu.61), on a device whose `coop_matrix()` is true (else a `GpuError`):
the weights and activations of each step rounded to half precision, the products summed in `float` in the driver's order,
within the bound of `gemm_f_pipeline(dev, bt, true, true)`; its jobs are those of `gemm_f_job_shape` (`br` 64) and
`gemm_k_job`. Where `coop_matrix()` is true (on CUDA from compute capability 7.5, `AIL_GPU_CUDA_COOP=0` off), a `Prefiller` whose weights' tile is half precision runs its products of more
than 16 tokens this way (MLX and K-quant, the batched head too), with tiles of 64 tokens past 32 tokens, else 32
(`AIL_GPU_GEMM_TILE` 32 or 64 sets it). tests/cases/std_gpu_gemmc.ail checks it against the dequantised product and
`gemm_k_pipeline` (kksimp/ail#2508). `quant.gemm_x_pipeline(dev, g)` (Metal only, else a `GpuError`) and
`quant.gemm_x_job(p, g, w, sc, bi, x, bias, out, rows, cols, ntok, group, sfmt, hasb, ostride, obase, offs)` are the MLX matrix's
product in the tile shape of MLX's own quantized product (`tools/gpu/msl/gemmx.h`, an algorithm port of MLX's MIT-licensed
`affine_qmm_t`): a `quant.GemmX` `g` of `bm` tokens (32 or 64, or 8 or 16 with `wm` 1 for few tokens; 8 needs `bk` 64) by `bn` rows (32, 64 or 128) by `bk` columns a step (32 or 64,
`cols` a multiple of it), `wm` SIMD groups along the tokens by 4 / `wm` along the rows (1, 2 or 4; 2 x 2 as MLX) whose 8 x 8 fragments are loaded element by element from half-precision tiles
(`hmma`: half fragments, else float; `sgl`: `simdgroup_load`; `xf`: an f32 activations' tile; `db`: two sets of tiles, one
barrier a step; `pf`: the next step's loads before the products; `xh`: half activations in device memory), the results
stored from the fragments to `out` as `gemm_f_job_shape`; the tiles must fit 32 KiB, any other shape traps. Its error is
`gemm_f_pipeline(dev, bt, true, true)`'s (`gemm_f_pipeline(dev, bt, true, false)`'s with `xf` or `xh`). With `g.fmt` 8 (the
word `q8`; 0, the default, is the MLX matrix) the pipeline multiplies a Q8_0 matrix in the file's blocks, and
`quant.gemm_x_job_q8(p, g, w, x, bias, out, rows, cols, ntok, hasb, ostride, obase, offs)` is its job, with the arguments and
results of `gemm_k_job`, within the same error. `g.fmt` (the word `fmtN`) also takes the other GGUF formats of `quant.gemm_x_block(fmt)`,
which gives the weights of a block (256 for 2 to 6, Q2_K to Q6_K; 32 for 8 Q8_0, 16 F16, 17 BF16, 40 Q4_0, 41 Q4_1, 50 Q5_0 and 51 Q5_1;
0 for a format without a kernel), in the shapes with `bn * bk` 16 or 32 times `g.nt`, the threads of a threadgroup (128, or 256 with the word `t256`; any other traps; Q8_0 any shape), and
`quant.gemm_x_job_k(p, g, w, up, x, bias, out, res, rows, cols, ntok, hasb, ostride, obase, offs)` is their job, `cols` whole blocks,
with the epilogues below; with `g.glu` `w` holds the gate's `rows` rows and `up` the up product's, else `up` is not read. On Metal a
`Prefiller` whose weights' tile is half precision runs its GGUF products of more than 16 tokens this way, the head's too
(`AIL_GPU_GEMM_KQ=0` or `AIL_GPU_GEMM_KERNEL=u4f` keep `gemm_k_pipeline` and `KQuant.block_at`), in 64 64 32 hmma nopf (Q4_K and Q6_K
by 128 tokens or more in 64 128 64 hmma nopf t256; 32 64 32
hmma nopf up to 32 tokens; up to 32 tokens left after whole tiles of 64 in a tile of 32 or 16, `AIL_GPU_MX_SPLIT=0` off) or the shape of a knob below (one with another `bn * bk` runs as 32 64 32; `AIL_GPU_MX_LONG` and `AIL_GPU_MX_REST` set the shape of the tiles of 64 and of the smaller ones) and with the epilogues of
the MLX products, the SwiGLU where gate and up have
one format; tools/gpu/layer/kxbench.ail times each format against the product it replaces. On Metal (unless
`AIL_GPU_GEMM_KERNEL=u4f`) a `Prefiller` whose weights' tile is half precision runs its MLX products of more than 16 tokens
this way, the shape from `AIL_GPU_GEMM_MX` ("BM BN BK" then any of hmma, xf, sgl, db, nopf; `quant.gemm_x_knob()`, named
by `GemmX.name()`; also wm1, wm4, xh), or per product from `AIL_GPU_MX_QKV`, `AIL_GPU_MX_O`,
`AIL_GPU_MX_GU` and `AIL_GPU_MX_DOWN` when set; with neither knob set 64 64 32 hmma nopf, by 128 tokens or more 64 128 64 hmma nopf t256,
and the smaller tiles named above (16 64 32 with wm1). A `Prefiller` makes the pipelines its passes take
when it opens (`AIL_GPU_MX_WARM=0`: at first use). `quant.gemm_x_job_ex(p, g, w, sc, bi, x, bias, out, res, rows, ...)` adds the
epilogues: with `g.res` each output is `res` at the same place plus the product (`Ops32.add`'s bits); with `g.glu` the weights'
rows are a gated product's gate then up rows, `rows` the output's, and each output is SwiGLU's `g / (1 + exp32(-g)) * u` of
std.gpu.36 in the same f32 operations (`swiglu_tok_f32`'s bits), written as half precision with `g.oh` (the bits the next
product's tile would round it to). The `Prefiller` adds the residual of o and down in their products (`AIL_GPU_MX_RES=0` turns
it off) and makes the SwiGLU of a gated SiLU feed-forward in the gate_up product (`AIL_GPU_MX_GLU=0`), with
`AIL_GPU_MX_OH=1` as half precision read by the down product with `xh` when that adds its residual: the same numbers as the
separate passes, with three dispatches a layer fewer. tests/cases/std_gpu_gemmf.ail checks every shape and epilogue on Metal,
tools/gpu/test_gemmx.sh runs the kernel as C++ against a double-precision product and the epilogues' bits against the plain
kernel followed by the passes, and tools/gpu/layer/mxbench.ail times it against `gemm_u4f`.
*(ADR 1468, ADR 1476, ADR 1477, ADR 1552, ADR 1938)*

```ail rules=std.gpu.55 norun
use std.gpu
use std.gpu.quant

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no device")
        return
    w := dev.upload(bytes.from_list([0x21.to_u8() for _ in 0..32 * 16]))?
    # one group a row: the scale 1.0 (half 0x3C00) and the bias 0 of each of the 16 rows
    sc := dev.upload(bytes.from_list([(if i % 2 == 1 then 0x3C else 0).to_u8() for i in 0..32]))?
    bi := dev.upload(bytes.from_list([0.to_u8() for _ in 0..32]))?
    x := dev.buffer(4 * 2 * 32)?
    x.write_f32([1.0 for _ in 0..64])
    out := dev.buffer(4 * 2 * 16)?
    p := quant.gemm_f_pipeline(dev, 8, false, false)?
    dev.run_all([quant.gemm_f_job(p, w, sc, bi, x, out, out, 16, 32, 2, 32, 0, false, 8, [])])?
    print(out.read_f32(32)[0])
```

**std.gpu.56** — *(experimental)* `std.gpu.kv8`: the 8-bit key and value cache of `type.bytes.57` on a device. `kv8.pipelines(dev)`
compiles its kernels (on Vulkan and CUDA as std.gpu.61 translates them; a Vulkan device whose `msl_simd()` is false gets a
`GpuError`); a cache holds `nkv` KV heads of `maxn` rows, a row being the `hd / 32`
Q8_0 blocks of one position (`kv8.cache_bytes(nkv, hd, maxn)` bytes, KV head after KV head), and `k.write_job(x, half, cache, nkv,
hd, maxn, pos)` writes the token at `pos` from `x` (`nkv * hd` numbers, halves when `half`, else `f32` rounded to half): the
bytes `push_q8_0` writes for the same halves, bit for bit. `k.attn_jobs(q, kc, vc, scratch, out, n, nh, nkv, hd, maxn, scale)`
is one token's attention over positions `0 .. n - 1` in two dispatches: chunks of 256 positions (the query rounded to `i8` a block
of 32 by its largest magnitude, each score the exact integer dots of four bytes scaled and summed in single precision, the chunk's
largest score, its exponentials and its weighted values), then one threadgroup a head that merges the chunks. `out` gets `nh * hd`
`f32`; `scratch` holds at least `kv8.scratch_bytes(nh, hd, n)` bytes; `nh` is a multiple of `nkv`, `hd` is 64 or 128 and there is
no position limit beyond `maxn`. The
order of the float sums is the GPU's: the outputs are within `2e-4` of the largest value of the CPU path of `type.bytes.57`, not
its bits. Shapes outside these trap. tests/cases/std_gpu_kv8.ail checks both. *(ADR 1470)*

```ail rules=std.gpu.56 norun
use std.gpu
use std.gpu.kv8

fn main() ! gpu.GpuError
    dev := gpu.open() else
        print("no device")
        return
    k := kv8.pipelines(dev)?
    cache := dev.buffer(kv8.cache_bytes(1, 32, 4))?
    x := dev.buffer(4 * 32)?
    x.write_f32([1.0 for _ in 0..32])
    dev.run_all([k.write_job(x, false, cache, 1, 32, 4, 0)])?
    print(cache.take(34).i8(2))          # 127: 1.0 over the scale 1 / 127
```

**std.gpu.62** — *(experimental)* Model options of the Prefiller. `TokenCfg` gains `act` (0 SwiGLU, 1 GeGLU with GELU in
its tanh form), `att_scale` (0 for `1 / sqrt(hd)`), `att_cap` (scores become `cap * tanh(s / cap)`), `swa` (the window: a
token at position `p` attends `p - swa + 1 .. p`) and `freqs_swa` (the window layers' rotation frequencies); `TokenLayer` gains
`qn` and `kn` (the RMSNorm of each query and key head after the qkv product, before RoPE: `hd` weights shared by
the heads, or `nh * hd` and `nkv * hd` for one norm over all of them), `post1` and `post2` (the RMSNorm of the attention's and
of the feed-forward's output before each is added to the residual) and `swa`. The query width `nh * hd` may differ from `dim`.
All default to none. `Decoder.plain()` is whether a model has none of them and `nh * hd` is `dim`. A model that is not runs in the float modes
with K-quant matrices only: `Decoder.step` then runs its own plan (the products with `f32` inputs, the q and k norms before
RoPE, so not with a qkv bias, the attention of std.gpu.32 to std.gpu.35 with the options' scores, the post norms, GeGLU),
and `Prefiller.run` the same options over a batch (no tree pass). `STEP_AHEAD` works on Metal for a model whose layers all have the plain attention below and one table of rotations. On Metal the attention is the plain model's, `attn_fmx` for a batch
and `attn_two_h` or its split form for a step, where the options leave it plain scores: at most a scale of its own (`att_scale`),
no cap and no window (`attn_decm` of std.gpu.50 from position 1,024 for a step); else it is the generic one (`AIL_GPU_OPT_ATTN=0` keeps that for a step). Metal also joins small steps: the scaled add before a norm
and the RMSNorm (`add_norm_tok_f32`, the squares summed in its own order), and a batch's RoPE and cache write (`rope_kv_tok_f32`, the
bits of std.gpu.30 and std.gpu.31); `AIL_GPU_OPT_JOIN=0` keeps them apart. `Prefiller.read_logits()` is the last token's logits after a run without `all`.
The numbers are those of the float mode (std.gpu.52), within its error of the CPU's. *(ADR 1677)*

`TokenLayer.moe` (one `TokenMoe`, or none) makes the feed-forward a mixture of experts: the router's product, then for each
token the `used` best of `n` experts (`kquant.ExpertShape`: `gating` 0 the softmax of the router's logits, 1 their sigmoid, 2
the best logits with the softmax over the picked ones; `sel_bias` added to pick, not to weigh; `norm` the weights over
their sum, then times `scale`), their gated products (`act` 0 SiLU, 1 GELU in its tanh form, 4 ReLU, 5 `y * sigmoid(1.702 y)
* (clamp(u, -7, 7) + 1)` with `y = min(g, 7)`) and the weighted sum. The expert matrices stay stacked as GGUF's `ffn_*_exps`,
one part each in any format of std.gpu.53, a fused gate and up by `stride`, `goff` and `uoff`. The layer's `gu` and `down` are
then the shared expert's, times the sigmoid of `sh_gate`'s product with the input where given, or `no_mat(dev)`; their width
may differ from `TokenCfg.ffn`, the widest. `raw`: the router reads the layer's input. The kernels (`kquant.open_experts`,
tools/gpu/msl/experts.h) are one thread a number with no SIMD-group operations, for a step and for a batch. On Metal
`ExpertShape`'s products use SIMD groups instead (ADR 1912): a step's picked experts in the lanes of std.gpu.53
(`tools/gpu/msl/expertss.h`), the parts of the gate's and the up product's row, or of all the picks' rows of the down product, one
list for the 32 lanes, so none waits while a short row is made; and a batch's tokens grouped by expert. A step's RoPE, its cache write and the attention are one job below position `STEP_SPLIT_FROM` (`attn_rope_hp`; `AIL_GPU_OPT_JOIN=0` keeps two). In a batch `experts_pick_g` picks for each token, `experts_sort`
sorts the tokens' picks by expert and cuts each expert's list into tiles of 64 and of 16 tokens, and `gemm_mx` with `MX_MOE` runs one
threadgroup a tile and output block, as many as the picks could ever need, one without picks ending at once: a weight is read once for a
tile, not once for each token. Gate and up are made together with the activation between them; `experts_sum` adds each token's outputs in pick order. The
tiles follow the mean picks an expert has in the batch (`Experts.tile`): from 32 an expert's picks fill tiles of 64 and what is left
goes in tiles of 16 (more than 48 left take a 64), below it all tiles are of 16, and below 1 the kernels of a step serve the batch.
`AIL_GPU_MOE_TILE` sets them ("64 16", one number for one size, 0 turns the grouping off). The picks and their weights are the same numbers either way; the sums are in another order, within std.gpu.53's bound.
tools/gpu/test_experts.sh runs the grouping and every format's tiles as C++ against a double-precision product.
tests/cases/std_gpu_token_moe.ail checks four such models as std_gpu_token_ln.ail does. *(ADR 1677, ADR 1912)*

**std.gpu.63** — *(experimental)* Residual scale and missing pre-norms. `TokenCfg.res_scale` (default 1) multiplies the
attention's and the feed-forward's outputs, after their post norms, before each is added to the residual;
`TokenLayer.pre1` and `pre2` (default true) say whether the RMSNorm `ln1` comes before the attention and `ln2` before the
feed-forward: where false that product reads the residual itself and the norm's buffer is not read (models that norm only
after). A model with any of them is not `plain()` and runs as std.gpu.62's do, in `Decoder.step` and `Prefiller.run`; the
scaled add is one job (`add_scale_f32`), or on Metal in a step part of the product before it, as is the experts' sum of std.gpu.62 (ADR 1912). tests/cases/std_gpu_token_res.ail checks the steps' logits against a
double-precision reference and the batch's tokens against the steps'. *(ADR 1677)*

**std.gpu.64** — *(experimental)* LayerNorm, parallel blocks and plain feed-forwards. With `TokenCfg.norm_ln` the norms
before the attention and the feed-forward and the final norm are LayerNorm (the mean taken out, then the weight, then
`TokenLayer.ln1b`, `ln2b` or `TokenCfg.lnf_b` where not empty; one job, `ln_tok_f32`); q, k and post norms stay RMSNorm.
`TokenCfg.parallel` makes each block parallel: the feed-forward reads the block's input through `ln2` (with `pre2` false,
the attention's normed input) and the attention's and the feed-forward's outputs both join that input. A layer with
`TokenLayer.gated` false has a plain feed-forward, `down(act(up))`: its `gu` holds the up rows only and `TokenCfg.act` is 0
(SiLU), 1 (GELU in its tanh form), 2 (ReLU squared), 3 (GELU in its erf form) or 4 (ReLU) (`act_tok_f32`). A model with any of them is not `plain()` and runs
as std.gpu.62's do. On Metal a step encodes a parallel block, or one whose o or down product has a bias, with
`gpu.ENC_CONCURRENT`: the feed-forward's product beside q, k and v, its activation beside the RoPE and cache write, and the bias added
to the residual beside a norm (`AIL_GPU_OPT_FLOW=0` for one job after another, 1 on the other devices too): the same numbers but for
the order of those sums. tests/cases/std_gpu_token_ln.ail checks the steps' logits against a double-precision reference and
the batch's tokens against the steps'. *(ADR 1677, ADR 1938)*

**std.gpu.65** — *(experimental)* ALiBi. `TokenCfg.alibi` holds each query head's slope (empty for none): a head's score
of the key at position `t` for the query at `p` gains `slope * (t - p)` after the scale and before the soft cap and the
window, in `Decoder.step` and `Prefiller.run` (`attn_scores_opt_tok_f32`). A model with it is not `plain()`.
tests/cases/std_gpu_token_ln.ail covers it. *(ADR 1677)*

**std.gpu.66** — *(experimental)* `std.gpu.dit`: the pieces of a diffusion transformer block beside
the products (`quant.gemm_f_job_threads`) and the flash attention. `dit.open(dev)` compiles `DitKernels`; its jobs are
`ln_mod` (layer norm with no weight, then `* (1 + scale) + shift` read from a modulation vector at two offsets),
`norm_rope` (each head's RMS norm with a weight, then each interleaved pair turned by a row of cos and sin tables;
`hd / 2` a power of two up to 256), `add_gated` (`x += gate * y`, the gate a row of the modulation vector), `swiglu`,
`cols` (a column range of token-major rows into another's) and `half` (to half precision, the layout the flash attention
reads), and for the music DiT `rms_mod` (RMS norm with a weight, then the same modulation; zeros give the plain norm),
`norm_rope_h` (`norm_rope` with the halves of a head paired, `List.rope`'s rotation) and `attn` (f32 attention of query
heads over key heads in place in token-major rows, every position or a symmetric window of `win` either side when the
keys outnumber it; one threadgroup of 32 a query head). f32 in the GPU's order, not the CPU's bits. Plain threadgroup
kernels: Metal and Vulkan (std.gpu.61).
`attn_flash_mx` attends every query to every key when the batch sits past the keys: `pos0 = n - 1`, `ntok = n`, one part
of `span = n`. tests/cases/std_gpu_dit.ail checks each job against the same arithmetic on the CPU. *(ADR 1639)*

## 1-D convolutions (`std.gpu.conv`)

**std.gpu.67** — *(experimental)* `use std.gpu.conv`: `conv.open(dev)?` compiles `conv_win_f32`, the product of f32
weights (`heads` rows of `k` numbers) with f32 activations read as overlapping windows, so a 1-D conv needs no im2col copy
(kksimp/ail#2814). `cv.job(w, x, b, sa, sib, res, out, s)` is one dispatch for `run_all`, sized by a `conv.Shape`: key `t`
(of `n`) is `k` numbers of `x` from element `xbase + t * step`, read `ch` at a time from rows `rj` elements apart, so with
time-major rows of `ch` channels and tap-major weights (`std.audio.conv`'s layout) `step = stride * ch` and `rj = dil * ch`
make a conv of any stride and dilation. With `snake` each number `v` is read as `v + sib[c] * sin(sa[c] * v)^2`, `c` its
place modulo `ch`; then `bias` adds `b[h]` and `res` adds `res` at the output's place. Output `(t, h)` goes to row
`t * om + oa + h / pw`, column `h % pw` (`ostride` numbers a row), and rows outside `0..orows` are dropped: a plain conv has
`pw = heads`, `om = 1`, `oa = 0`, and a transposed conv by `s` with kernel `2 s` is one job of `s * oc` heads (phase `r`,
channel `o` at head `r * oc + o`) over keys of two input rows with `pw = oc`, `om = s`, `oa = -s / 2`. Every element read
must lie inside `x` (pad with zero rows; the snake of 0 is 0). Threadgroups of 256 threads make tiles of 128 keys by 128
heads (8 x 8 f32 sums a thread, 8 numbers a step), on Metal of 64 keys by 128 heads (4 x 8) with the sums' loops unrolled
in full, but 64 by 64 where 128-head tiles would leave more heads empty than 64-head ones (17 to 64, 129 to 192 and so
on), and convs of at most 16 heads tiles of 256 keys by 16 heads; `AIL_GPU_CONV_TILE=64` takes 64 x 64 tiles (4 x 4
a thread) for every conv and `128` the 128 x 128 ones on Metal too. Sums are fused multiply-adds in the order of the `k` numbers, the same in every tile; no bit promise against the CPU. It runs on Metal, and where
`dev.msl()` on Vulkan and CUDA through `std.gpu.msl`. `tools/gpu/test_convwin.sh` runs the kernel as C++ against convs in
double; tests/cases/std_gpu_conv.ail checks its translation on every host and, where a device runs it, plain, strided,
dilated and transposed convs within `1e-3` of convs computed in AIL. *(ADR 1675)*

```ail rules=std.gpu.67 norun
use std.gpu
use std.gpu.conv

fn main() ! gpu.GpuError
    dev := gpu.open()?
    cv := conv.open(dev)?
    # a k3 conv of 2 channels to 1 over 4 rows, padding 1: rows 0 and 5 of x are zero
    x := dev.buffer(12 * 4)?
    x.write_f32([0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 0.0, 0.0])
    w := dev.buffer(6 * 4)?
    w.write_f32([1.0, 0.0, 1.0, 0.0, 1.0, 0.0])
    out := dev.buffer(4 * 4)?
    s := conv.Shape(n: 4, heads: 1, k: 6, step: 2, xbase: 0, ch: 2, rj: 2, ostride: 1, om: 1, oa: 0, orows: 4, pw: 1,
        snake: false, res: false, bias: false)
    dev.run_all([cv.job(w, x, w, w, w, w, out, s)])?
    print(out.read_f32(4))
```

**std.gpu.69** — *(experimental)* `conv.open2(dev, conv.Kind2(f16: false, half: false, split: false))?` compiles the 2-D product of
`std.gpu.conv`, and `c.job(w, x, b, res, out, s)?` is one job for `run_all`, sized by a `conv.Shape2`. The input is `h` x `w`
positions of `cin` f32 numbers, channels last: position (y, x) starts at number `xat + (y * w + x) * xs` (`xs` 0 means `cin`).
The weights are `heads` filters of `kh * kw * cin` numbers (tap row, tap column, channel) from number `wat` of their buffer, f32
or, with `f16`, half precision as stored. With stride `sh` x `sw`, zero padding `ph` x `pw` and dilation `dh` x `dw`, output (y, x) of
filter `f` is the sum of tap (m, n) times input position `(y * sh - ph + m * dh, x * sw - pw + n * dw)`, zero outside the input,
over `(h + 2 ph - dh (kh - 1) - 1) / sh + 1` rows (`s.out_h()`, and `s.out_w()` likewise). With `transposed`, input position
(y, x) adds tap (m, n) to output `(y * sh - ph + m, x * sw - pw + n)`, overlapping windows summing, over
`(h - 1) sh - 2 ph + kh + oph` rows; it has no dilation. Output (y, x), channel `f` goes to
`out[(y * out_w + x) * ostride + obase + f]` (`ostride` 0 means `heads`); numbers between are not written. In order, `bias` (the
default) adds `b[f]`, a negative result is multiplied by `slope` (default 1.0; 0.0 is ReLU), `gelu` takes std.gpu.68's erf
GELU, and `res` gives `res + scale * v` with `res` read at the output's place.
Weights widen exactly and sums are f32, within 4e-6 of the sum of the terms' magnitudes in the tests' shapes; `half` rounds
the activations and f32 weights to half precision (within 2e-3; beyond 65504 a number becomes infinite) where that is faster: on
Metal, and on devices with cooperative matrices (`dev.coop_matrix()`), an NVIDIA card's tensor cores under CUDA and Vulkan; elsewhere it changes nothing.
`split`, for `f16` weights, takes the tensor cores as in std.gpu.68: activations below 65504 count with 22 of their 24 bits, within 4e-6 of that sum;
elsewhere, and with f32 weights, it changes nothing. `half` and `split` together are a `GpuError` from `open2`. The tiles, `c.tiles`, are chosen by the number of
rows (`heads`, times `sh * sw` when transposed), one of 128 by 64 on tensor cores, and `AIL_GPU_TILE` sets them as in std.gpu.68. The
numbers are the GPU's, with no bit promise against the CPU. A size below 1, a negative padding or offset, a kernel that fits
nowhere, a filter of more than 2^20 numbers (`kh * kw * cin`), or a buffer too small for the shape is a `GpuError` starting `std.gpu.69` from `job`; nothing runs. `out` may be `x` only
where the channels written are not channels read. It needs `dev.msl_simd()`, as std.gpu.68; elsewhere `open2` is a `GpuError`.
For a convolution along one side, std.gpu.67's kernel is faster with few input channels, and often on CUDA (ADR 1687 has the times).
`conv.source2(kind, rows, portable)` is its MSL. `tools/gpu/test_conv2d.sh` runs the kernel as C++ against double precision;
tests/cases/std_gpu_conv2d.ail checks its translation on every host and its numbers where a device runs it;
`tools/gpu/layer/conv2dbench.ail` times it. *(ADR 1687)*

```ail rules=std.gpu.69 norun
use std.gpu
use std.gpu.conv

fn main() ! gpu.GpuError
    dev := gpu.open()?
    c := conv.open2(dev, conv.Kind2())?
    # the sum of each 3 x 3 window of a 2 x 2 picture of ones
    x := dev.buffer(4 * 4)?
    x.write_f32([1.0, 1.0, 1.0, 1.0])
    w := dev.buffer(9 * 4)?
    w.write_f32([1.0 for _ in 0..9])
    s := conv.Shape2(h: 2, w: 2, cin: 1, heads: 1, kh: 3, kw: 3, ph: 1, pw: 1, bias: false)
    out := dev.buffer(s.out_h() * s.out_w() * 4)?
    dev.run_all([c.job(w, x, w, w, out, s)?])?
    print(out.read_f32(4))              # [4.0, 4.0, 4.0, 4.0]
```

## Products over f16 and bf16 weights (`std.gpu.dense`)

**std.gpu.68** — *(experimental)* `use std.gpu.dense`: `dense.open(dev, dense.Kind(bf16: false, gelu: false, half: false, split: false))?`
compiles a product over weights stored as f16, or bf16 with `bf16`. `p.job(w, x, bias, out, s)` is one job for `run_all`,
sized by a `dense.Shape`: row `r` (of `rows`) of token `t` (of `ntok`) is the sum over the `cols` columns of
`w[wat + r * cols + c] * x[t * cols + c]`, plus `bias[r]` where `biased` (the default), at `out[t * ostride + obase + r]`
(`ostride` 0 means `rows`). With `add` the result, after any GELU, is added to the number `out` holds there, a residual;
otherwise it is written over it. `x`, `bias` and `out` are f32; `wat` counts 16-bit numbers from the start of `w`'s buffer and may be
any, so `w` can be a whole model file mapped by `dev.map_range(file, 0, file.len())`. `cols` may be any number. The weights
widen to f32 exactly and every sum is f32: the error against the exact sum is at most 4e-6 of the sum of the terms'
magnitudes in the tests' shapes, for f16 and for bf16. With `half` the activations and the bf16 weights are rounded to half precision as they are read
(within 2e-3 of that sum; beyond 65504 a number becomes infinite; f16 weights stay exact) where that is faster: on Metal, and
on devices with cooperative matrices (`dev.coop_matrix()`, std.gpu.61), an NVIDIA card's tensor cores under CUDA and Vulkan; elsewhere `half` changes nothing.
`split` also takes the tensor cores, with nearly all of f32's digits: an activation is multiplied as two halves, its first 11 bits and the
rest rounded to half precision, so 22 of its 24 bits (at best to 2^-25), sums are f32 and f16 weights exact, within 4e-6 of that sum; bf16 weights are rounded
to half, and activations must stay within 65504 (one beyond it may give a sum that is not finite). Elsewhere, Metal included, `split` changes nothing. `half` and `split` together are not a kind (a trap). With `gelu` the result is
`gelu(sum + bias)`. A product makes tiles, `p.tiles`, of a size chosen by `ntok`: on Metal 8 tokens by 128 rows up to 8 tokens, 32 by 64 up to 64
and 64 by 64 above (32 by 64 where the larger tile would make 32 tokens more and those are over a sixteenth of `ntok`;
`AIL_GPU_TILE=32x64` takes 32 by 64 for all of them, to compare), on CUDA and Vulkan 32 by 32 up to 64 tokens, 64 by 64 up to 256
and 128 by 128 above, and on tensor cores 64 by 64 up to 256 tokens and 64 by 128 above. There the environment variable `AIL_GPU_TILE=64x128` makes every tile 64 tokens by 128 rows, both multiples of
16, and `AIL_GPU_TILE=simd` takes the SIMD-group tiles, to compare them; `AIL_GPU_TILE=64x128x16` is `half`'s and `split`'s tile on tensor cores,
tokens a multiple of 32, rows of 64, with 16 or 32 columns a step.
One token takes a kernel without tiles (`dense_gemv`), in f32 also with `half` and `split`. It needs
`dev.msl_simd()` (Metal, CUDA, and Vulkan where std.gpu.61's SIMD-group kernels run); elsewhere `open` is a `GpuError`.
`dense.ops(dev)?` compiles two jobs that need only `dev.msl()`. `o.gelu(x, out, n, offs)` is the erf GELU,
`x * (1 + erf(x / sqrt(2))) / 2`, of `n` numbers, in place if `out` is `x`; it is computed as
`max(x, 0) - |x| * exp(-x * x / 2) * t * P(t)`, `t = 1 / (1 + 0.19 |x|)`, `P` of degree 9, within `2e-6 (1 + |x|)`.
`o.probs(q, k, out, nq, nk, hd, scale, qs, qc, ks, kc, offs)` writes one attention head's weights, the softmax over the `nk`
keys of `scale * (query . key)`, as `nk` f32 numbers a query: query `t` is `hd` (at most 256) f32 numbers at column `qc` of rows of
`qs`, key `p` at column `kc` of rows of `ks`, the layout of `std.gpu.dit`'s `attn`. The numbers are the GPU's, with no bit promise
against the CPU. `dense.source(kind, ntok, portable)` is a product's MSL. `tools/gpu/test_dense.sh` runs the kernels as C++
against double precision; tests/cases/std_gpu_dense.ail checks their translation on every host and their numbers where a
device runs them; `tools/gpu/layer/densebench.ail` times them. *(ADR 1682)*

```ail rules=std.gpu.68 norun
use std.gpu
use std.gpu.dense

fn main() ! gpu.GpuError
    dev := gpu.open()?
    p := dense.open(dev, dense.Kind())?
    # a 2 x 3 f16 matrix by one token
    mut b := List[u8]()
    for v in [1.0, 2.0, 3.0, 0.5, 0.0, -1.0]
        b.push_f16_le(v)
    x := dev.buffer(3 * 4)?
    x.write_f32([1.0, 1.0, 2.0])
    out := dev.buffer(2 * 4)?
    s := dense.Shape(rows: 2, cols: 3, ntok: 1, biased: false)
    dev.run_all([p.job(dev.upload(bytes.from_list(b))?, x, x, out, s)])?
    print(out.read_f32(2))              # [9.0, -1.5]
```

**std.gpu.71** — *(experimental)* A product of std.gpu.68 over weights rearranged once, on Metal only.
`dense.open_packed(dev, dense.Kind(bf16: false, gelu: false))?` compiles it; `half` and `split` change nothing. `dense.packs(dev)` says
whether it works on `dev`: on Metal, and false with the environment variable `AIL_GPU_PACKED=0`; elsewhere `open_packed` is a
`GpuError` starting `std.gpu.71`, and the program takes `dense.open`. `p.pack(w, wat, out, at, rows, cols, offs)` is the job that
writes the packed form of the `rows` x `cols` matrix at 16-bit number `wat` of `w` to `out` from its 16-bit number `at`:
`dense.packed_len(rows, cols)` numbers, `rows` rounded up to a multiple of 32 times `cols` rounded up to one of 8, the same f16 or
bf16 patterns in another order and zeros for the rest; `out` must not overlap the matrix. `p.job(w, x, bias, out, s)` is
`Product.job` with `w` the packed matrix and `s.wat` its first number: the same sums as std.gpu.68 in f32 (within 4e-6 of the sum of the
terms' magnitudes; the order of a sum's terms is the same, 8 columns a step), bias, GELU, `add`, `ostride` and `obase`, for any
`ntok` and `cols`. A threadgroup is one SIMD group making 32 tokens by 32 rows, its weights and activations read where
they are. It costs a second copy of the weights, so it fits a program that uploads or converts them anyway, not one that
maps a model file. `tools/gpu/test_dense.sh` runs both kernels as C++; tests/cases/std_gpu_packed.ail checks the numbers on
Metal; `tools/gpu/layer/densebench.ail` times it beside the tiles. *(ADR 1742)*

```ail rules=std.gpu.71 norun
use std.gpu
use std.gpu.dense

fn main() ! gpu.GpuError
    dev := gpu.open()?
    if not dense.packs(dev)
        return
    p := dense.open_packed(dev, dense.Kind())?
    # a 2 x 3 f16 matrix by one token
    mut b := List[u8]()
    for v in [1.0, 2.0, 3.0, 0.5, 0.0, -1.0]
        b.push_f16_le(v)
    packed := dev.buffer(2 * dense.packed_len(2, 3))?
    x := dev.buffer(3 * 4)?
    x.write_f32([1.0, 1.0, 2.0])
    out := dev.buffer(2 * 4)?
    s := dense.Shape(rows: 2, cols: 3, ntok: 1, biased: false)
    dev.run_all([
        p.pack(dev.upload(bytes.from_list(b))?, 0, packed, 0, 2, 3, []),
        p.job(packed, x, x, out, s),
    ])?
    print(out.read_f32(2))              # [9.0, -1.5]
```

## CUDA (`gpu.open_cuda`, `std.gpu.ptx`)

**std.gpu.58** — *(experimental)* `gpu.open_cuda()` opens an NVIDIA device through the CUDA driver (`libcuda.so.1` on Linux,
`nvcuda.dll` on Windows, both found by one `extern c` declaration, `ffi.load.1`): device 0, or the number in `AIL_CUDA_DEVICE`.
It fails with a `GpuError` of this rule where there is no driver or no device; off macOS, `gpu.open()` opens it where a CUDA
driver finds a device, and the Vulkan device otherwise; `AIL_GPU=cuda` or `AIL_GPU=vulkan` picks the host. The device gives the same `buffer`, `upload`, `run` and `run_all` as the other hosts; its
buffers are device memory, and its jobs run in order, each seeing what the ones before it
wrote. The host's writes to a buffer go through 16 MiB of page-locked memory and return once the bytes are there, so
the device copies them while the program goes on, and jobs run later see them; reads wait for the work before
them and come back the same way (`AIL_CUDA_STAGE=0` leaves both to the driver, for timing). One task at a time writes or
reads a device's buffers. A `run_all` with the same kernels, threads and argument sizes as a run before
it is replayed as one CUDA graph captured from that shape (`AIL_CUDA_GRAPH=0` turns this off); the results are the same.
For that every kernel, translated from MSL (std.gpu.61) or not, reads its buffers' addresses, constants and thread count
from an argument block in device memory (`ptx.from_spirv_block`; `AIL_CUDA_BLOCK=0` passes those of the SPIR-V kernels by
value, and their runs are then not replayed).
The graphs of the last N shapes run twice are kept (`AIL_GPU_REPLAY_SLOTS=N`, 1 to 64, default 32; 1 keeps only the last run's
shape), so decode steps and short passes taken in turn, or layers with different numbers of jobs, each replay their own. A graph's stream waits for the copies made
before it (the argument blocks and buffer writes go on the legacy stream; `AIL_GPU_CU_ORDER=0` drops the wait, for timing).
Its kernels are the SPIR-V ones of the Vulkan host (std.gpu.22), translated by `std.gpu.ptx` (`ptx.from_spirv(words)`, or
`ptx.from_spirv_for(words, cc)` for the device's compute capability, which picks its tensor-core instructions) into PTX that
the driver compiles, so `u4i8_pipeline`, `quant_pipeline` and `decode_pipeline` serve both, with the CPU's integer
sums and binary64 bits; `force_soft_f64` does nothing there, since every NVIDIA device has binary64. PTX computes in no fewer than 16 bits, so arithmetic, shifts, bit operations, comparisons, `min`, `max`, `clamp` and `abs` of 8-bit numbers run in 32 bits and keep the low 8 of the result. `dev.cuda()` is true for
this host, and `dev.spirv()` (`p.spirv()` for a pipeline) is true for Vulkan and CUDA, the hosts that take SPIR-V kernels and
no MSL. `gpu.cuda_ptx(kind)` is the PTX of a kernel, on any host. No toolkit, `nvcc` or other compiler is involved.
tests/cases/std_gpu_cuda.ail translates every kernel and, with a device, compares `block_u4i8` with the CPU, launched and replayed. *(ADR 1494, ADR 1661)*

```ail rules=std.gpu.58 norun
use std.gpu

fn main() ! gpu.GpuError
    dev := gpu.open_cuda() else e
        print(e.why)
        return
    b := dev.buffer(8)?
    b.write_i32([1, 2])
    print("{dev.name()}: {b.read_i32(2)}")
```

**std.gpu.59** — *(experimental)* Vulkan on Windows and discrete GPUs. On Windows `gpu.open()` opens a Vulkan device as
std.gpu.22 does on Linux, through `vulkan-1.dll` (every AMD, NVIDIA and Intel driver installs it;
without it `open` fails with a `GpuError` that starts `std.gpu.1`). On a discrete GPU the buffers of
`dev.upload`, `dev.upload_range` and `dev.map_range` are device memory the host does not map, zeroed, filled through
a host-visible staging buffer (at most 64 MiB a copy) before the call returns, and visible to kernels submitted
after it; `Buffer.put_range`, `Buffer.take` and the `read_*` and `write_*` methods of such a buffer go through a
staging copy too. `dev.buffer(size)` stays host-visible: device memory the host maps where that heap is at least
1 GiB, else host memory, and the small mapped window of device memory (256 MiB on a discrete GPU without Resizable
BAR) only last; a memory type the driver refuses for lack of room is passed over for the next. Where that memory is
device memory the CPU does not cache (a discrete GPU's mapped window), `Buffer.take` and the `read_*` methods copy it on
the device into host memory the CPU caches and read that copy, kept and grown between reads. A read of at most 1,024
bytes is made in place, which costs less than the copy's submission. `dev.weight_buffer(size)` is a zeroed buffer of the kind
`upload` fills, for weights, caches and scratch that only kernels use: device memory also where `dev.buffer` takes host memory. A translated kernel's
argument blocks (std.gpu.61) go in one mapped buffer kept and grown between submits. A `run_all` whose jobs are all
translated kernels and whose kernels, thread counts, threadgroup widths and argument block sizes match the previous
such run (in the same order and chunks, with the same argument buffer) writes its argument blocks and submits the command buffers
recorded for that run again (one a chunk, std.gpu.50); `AIL_VK_REPLAY=0` records every run. The command buffers of the last N shapes run twice
are kept, as CUDA's graphs (`AIL_GPU_REPLAY_SLOTS`, std.gpu.58; default 1 here). `AIL_GPU_VK_TIMING=1` prints, for each run, the host's
record and submit times, the device time between timestamps around the jobs and the wall time; `2` also prints each
job's device time and records every run. Neither changes a result. `dev.force_local()` makes any
Vulkan device keep uploads in device memory and read its buffers through that copy, for testing; on Metal it does
nothing. *(ADR 1495)*

```ail rules=std.gpu.59 norun
use std.gpu

fn main() ! gpu.GpuError
    dev := gpu.open_vulkan() else
        print("no Vulkan device")
        return
    dev.force_local()
    w := dev.upload(bytes.from_list([7.to_u8() for _ in 0..64]))?
    print(w.take(4).len())
```

**std.gpu.60** — *(experimental)* `--accel` on Linux and Windows. The comprehensions std.gpu.6 offloads to Metal on
macOS run on a Vulkan device there (`libvulkan.so.1`, `vulkan-1.dll`; the best of discrete, integrated, virtual, other
and CPU devices with a compute queue and `shaderInt64`), under the same rules: the same subset, arguments, minimum,
`--deny accel`, `--deterministic`, fallback and `gpu.Vec` queueing (std.gpu.8). The kernel is SPIR-V 1.3 the compiler
emits for the same function (`compiler/spirv`): `int` is a 64-bit integer, `float` single precision, every float add,
subtract, multiply and divide without contraction, `and` and `or` evaluate their right side only when it decides, and
`sqrt`, `abs`, `min` and `max` are those of `GLSL.std.450`. A kernel outside that emitter's subset (a sized-integer
value, a float `%`) has no module and runs on the CPU off macOS; `AIL_PAR_LOG=1` says so. Buffers are host-visible
memory, as Metal's shared buffers are. *(ADR 1496)* Where a CUDA driver finds an NVIDIA device, the same comprehensions run
there first (std.gpu.58): the compiler adds the PTX `std.gpu.ptx` makes from the module, the driver compiles it, and
`AIL_GPU=vulkan` or `AIL_GPU=cuda` picks the host. Its buffers are device memory with a host copy kept in step, so a
kept list or `bytes` crosses to the device once. *(ADR 1494)*

```ail rules=std.gpu.60 norun
fn scale(xs List[float], k float, i int) float
    xs[i] * k

fn main()
    xs := [i.to_float() for i in 0..8192]
    ys := [scale(xs, 0.5, i) par for i in 0..8192]
    print(ys[3])
```

**std.gpu.61** — *(experimental)* MSL kernels on Vulkan. On a Vulkan device `dev.library(source)` and `dev.pipeline(source,
entry)` translate std.gpu's Metal Shading Language into SPIR-V 1.5 (`std.gpu.msl`), so the kernels of `quant`, `kquant`,
`decode`, `layer` and `token` run there with the jobs, buffers and constants they have on Metal. The subset is what those
modules use: the preprocessor (`#define` with parameters and `##`, `#if`, `#ifdef`, `__METAL_VERSION__` 300), C99
statements, `static inline` functions (every call is inlined), structs, `typedef`, one-level templates, default
parameters, scalar and vector types to 4 lanes (`half`, `packed_*`), `as_type`, pointer casts between buffer views,
`threadgroup` arrays (also through a pointer cast to another element type; a 16- or 8-bit store through one rewrites its
32-bit word, so threads must not store into the same word at once), barriers (`simdgroup_barrier` waits for its
own SIMD group alone: `bar.warp.sync` on CUDA), the `metal_stdlib` math the modules call,
SIMD-group sums, maxima, minima, shuffles and broadcasts over 32 lanes, and 8 x 8 `simdgroup_float8x8` and
`simdgroup_half8x8` matrices (`simdgroup_load`, `simdgroup_store`, `simdgroup_multiply`, `simdgroup_multiply_accumulate`,
`make_filled_simdgroup_matrix`), made with shuffles, two elements a lane. An expression has the type and the value it
has in Metal, also when it is known while translating: `uchar(511)` is 255, `c ? 1.5f : f(x)` is a `float`, and `uchar4 -
uchar4` stays `uchar4`; `round` takes halves away from zero on every device. Anything else is a `GpuError` starting
`std.gpu.61` that names the construct and kernel; `pipeline` reports it. So is a name declared twice in one block of a kernel
(a parameter counts as in the body's block), which Metal refuses too: the message gives both lines. This is a rule of the MSL
given to the device, not of AIL. Device pointers are buffer device addresses
(`bufferDeviceAddress`), so the device needs Vulkan 1.2 with that feature, and `shaderFloat16`, `shaderInt8` and 8- and
16-bit storage where a kernel uses them. A kernel with SIMD-group operations needs subgroups of 32 or 64 lanes, required
through `subgroupSizeControl` where the device offers it; elsewhere its pipeline fails with `std.gpu.61`. lavapipe, Mesa's
Vulkan on the CPU, runs at most 16 lanes whatever it reports, so it is one of those, unless `AIL_GPU_VK_SPLIT=1` (lavapipe
only, for checks): SIMD-group operations then go through `threadgroup` memory and barriers, slowly. A kernel with
barriers or SIMD-group operations runs whole threadgroups: a job's `n` must be a multiple of its `tg` (64 when `tg` is 0).
`precise::divide` and `precise::sqrt` are correctly rounded in f32, as Metal promises. A float converted to
`half` is rounded to it, as on Metal. In a source with `#pragma METAL fp
contract(off)` (the f32 profile) no multiply and add are fused, and on Vulkan f32 `/` and `sqrt` are also correctly
rounded there (Metal promises that only for the `precise::` forms); elsewhere division and `sqrt` are within the ULPs
Vulkan allows, and `fma` need not be fused (Vulkan does not promise it). `dev.msl()` is true where translated kernels run and `dev.msl_simd()` where those with SIMD-group
operations do; both are true on Metal and CUDA. On a CUDA device the SPIR-V goes on through `std.gpu.ptx` (std.gpu.58):
the threadgroup is a block of `tg` threads, SIMD-group operations are warp shuffles, and `exp`, `log`, `pow`, `sin`, `cos`
and `rsqrt` are the hardware's approximate forms (a half float computes them in `float`); a `double` given one of those
fails with `std.gpu.58`. On a CUDA device of compute capability 7.5 or more, a `simdgroup_multiply_accumulate(d, a, b, c)`
or `simdgroup_multiply(d, a, b)` whose `d` is a float matrix and whose `b` is a half matrix that the program only loads, stores
and passes as a product's `b` (with no initializer) is one tensor-core `mma.sync` (m16n8k8, f32 accumulators, the top 8 rows
of its 16): such a matrix is held by columns (two rows of one column a lane), `a` is rounded to half precision, and the sums
are in the tensor core's order. `AIL_GPU_CUDA_MMA=tf32` (compute capability 8.0 or more) rounds both to tf32 instead, which
keeps the f32 range; `AIL_GPU_CUDA_MMA=0` keeps the shuffles; `AIL_GPU_MSL_COLS=1` holds those matrices by columns on any
translated device with the shuffles, to test that layout. Products of two float matrices keep the shuffles.
tests/cases/std_gpu_gemmk.ail checks the K-quant product, exact in every form (kksimp/ail#2508).
On Vulkan and CUDA the subset also has 16 x 16 cooperative matrices at subgroup scope
(`SPV_KHR_cooperative_matrix`): `coop_half16x16_a`, `coop_half16x16_b` and `coop_float16x16_acc`, `coop_float16x16_acc(v)`,
`coop_load(m, p, stride, col_major)` and `coop_store(m, p, stride, col_major)` through a pointer into a `threadgroup` array of
the matrix's component type, or of vectors of it or of 32-bit numbers, whose bytes are then the elements one after the other
and whose vectors the stride counts (`col_major` a constant), and `coop_multiply_accumulate(d, a, b, c)`; a kernel with them is
`Kernel.coop`, never written for Metal, and runs only where `dev.coop_matrix()` is true: a CUDA device of compute
capability 7.5 or more (`AIL_GPU_CUDA_COOP=0` turns it off), or a Vulkan device listing
`VK_KHR_cooperative_matrix` with its `cooperativeMatrix` feature, half numbers and subgroups of 32, where `open` enabled
the extension. The driver's shapes come from an extension function the FFI cannot call, so the 16 x 16 x 16 half shape is
assumed from the vendor: NVIDIA by default, any device with the extension under `AIL_GPU_VK_COOP=1`; `AIL_GPU_VK_COOP=0`
never enables it (kksimp/ail#2508). On CUDA `std.gpu.ptx` holds a matrix as the `mma.sync` fragments (8 elements a lane:
for A and the accumulator, lane `l` has rows `l / 4` and `+8`, columns `2 (l % 4)`, `+1`, `+8`, `+9`; for B the same with k for
rows and n for columns, swapped), loads a half matrix whose rows are 16-byte aligned with one `ldmatrix.x4` (`.trans` across
the layout) and anything else element pairs at a time, and makes a product one `mma.sync` m16n8k16 a 8 columns from
compute capability 8.0 (two m16n8k8 at 7.5), its half products summed in `float` in the tensor core's order.
*(ADR 1501, ADR 1494)*

```ail rules=std.gpu.61 norun
use std.gpu

fn main() ! gpu.GpuError
    dev := gpu.open()?
    if not dev.msl()
        print("no MSL kernels here")
        return
    src := [
        "#include <metal_stdlib>",
        "using namespace metal;",
        "kernel void twice(device float *x [[buffer(0)]], uint i [[thread_position_in_grid]]) \{ x[i] = x[i] * 2.0f; }",
    ].join("\n")
    p := dev.pipeline(src, "twice")?
    x := dev.buffer(16)?
    x.write_f32([1.0, 2.0, 3.0, 4.0])
    dev.run_all([gpu.Job(p: p, bufs: [x], consts: [], n: 4)])?
    print(x.read_f32(4))
```

**std.gpu.72** — *(experimental)* Half sums. Where `dev.coop_half_sums()` is true (CUDA with `dev.coop_matrix()`, and NVIDIA's
Vulkan driver, unless `AIL_GPU_VK_COOP=1`), the 16 x 16 cooperative matrices of std.gpu.61 have a fourth type,
`coop_half16x16_acc`: an accumulator of halves, which NVIDIA's tensor cores sum at twice the rate of a `float` one. Every sum is
rounded to half precision and is infinite beyond 65504, so a kernel sums a few steps in it and adds them to a `float`
accumulator with `coop_add(d, h)` (`d += float(h)`).

On CUDA, sums, differences, products and `fma` of half vectors are `f16x2` instructions, two elements each with the same
results, and an integer division or remainder by a constant power of two is made of shifts, rounding to zero.
On every device the remainder of a negative number has the sign of the number: `-1 % 8` is `-1`.
tests/cases/std_gpu_gemmc.ail checks the half sums, tests/cases/std_gpu_divshift.ail the shifts.
*(ADR 1916)*

**std.gpu.73** — *(experimental)* Pipelines made ahead. Vulkan's driver compiles a translated kernel for each threadgroup width
at the first run that has it, one kernel after the other, and a large kernel takes it tens of milliseconds.
`dev.make_ready([gpu.Ready(p: pipeline, tg: width), ...])` compiles them now, up to 8 at once; `tg` is the `Job.tg` of the jobs
to come, 0 for the default. One that is there already is not made again. An error is the driver's for one of them, and the
others are kept. On Metal and CUDA a pipeline is ready as soon as it is made and the call does nothing. Results are the same
with and without it. tests/cases/std_gpu_vk_replay.ail calls it.
*(ADR 1916)*
