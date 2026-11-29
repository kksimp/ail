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
`b.read_i32(n)` access the memory from the start of the buffer.
*(ADR 1319)*

**std.gpu.4** — `Device.pipeline(source, entry) Pipeline ! GpuError` compiles
the MSL `source` and makes a pipeline of its kernel `entry`. A compile error,
or a missing kernel, is a `GpuError` that starts `std.gpu.4` and carries the
Metal compiler's text. `p.release()` frees it. *(ADR 1319)*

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
command buffer and waits once, so a pass of many small kernels costs one wait instead of one each. A dispatch sees what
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
so a pass of many kernels commits once; elsewhere the vector holds the list, so one program runs on every host. A kernel
call takes a vector as `v.as_list()` and binds its buffer without a copy (the dispatches run in program order); when
that call is not offloaded the vector's numbers are read first. `v.to_list()`, `v.get(i)` and `gpu.flush()` commit and
wait; `v.len()` does not. `v.free()` gives the device buffer back. `v.as_list()` traps on a vector that is still on the
device and is read by a call that was not offloaded. A device failure traps at the wait with a message that starts
`std.gpu.8`. Only `float` results; `int` and `f16` vectors and a `par for` that writes a vector are later steps.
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

**std.gpu.9** — *(experimental, provisional rule number)* `dev.upload(data bytes) Buffer ! GpuError` copies `data` once into
device memory. `dev.u4i8_pipeline()` is the pipeline of the integer kernel of `out.block_u4i8(w, xt, rb, g, r0, r1)`
(`type.bytes.24`), and `gpu.u4i8_job(p, w, xt, out, rb, g, r0, r1, tw)` is its dispatch for `run_all`: `w` the uploaded
packed weights, `xt` the uploaded `acts.block_i8(2 * rb)` (`tw` lanes), `out` a buffer of `(r1 - r0) * (rb / g) * tw` 32-bit
integers, equal element for element to the CPU's `List[int]`, read with `out.read_sums(n)`. The kernel does integer math only,
so it needs no `--accel` to be exact, but the module is only usable where Metal is. Several jobs chain in one command buffer
with no read back between them. *(kksimp/ail#1599, ADR 1349)*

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
kernel over `n` threads: `float` lists become `f32` buffers, `int` lists 64-bit integer buffers (an `int` result is a list of 64-bit integers, equal to the CPU's except where the CPU would trap), `bytes` (read with `u8`, `u16_le`, `u32_le`, `i32_le` or `i64_le`) are copied once and
kept (a `bytes` buffer stays tied to the object, which the runtime keeps alive; a long `float` list is kept by its full contents once it has been seen twice unchanged, so a changed list is never served from a stale buffer), a struct argument's `int` and `float` fields and the lists' lengths are
constants, and the result is the list of the kernel's results. Kernels are compiled with safe math (`MTLCompileOptions` `mathMode` safe and precise library functions, or fast math off before macOS 15) and `#pragma METAL fp contract(off)`, so no reassociation, no assumption of no NaN or infinity and no contraction of `a * b + c`. The result still differs
from the CPU's by `f32` rounding (ADR 0247) and the device's rounding mode and denormal handling, and an `int` computation that would trap on
the CPU (overflow, division by zero) is not trapped. The loop is offloaded only when `n`
is at least 4096 (`AIL_GPU_MIN=N` sets another minimum); if Metal is missing, the kernel does not compile or the run fails, the
comprehension runs on the CPU as it was written, and no later loop retries a failed
host. `--deny accel` and `--deterministic` keep every loop on the CPU, whatever `--accel` says.
Without `--accel` nothing is offloaded. *(ADR 1322, ADR 0247, ADR 0958)*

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
`libvulkan.so.1`, loaded on first use; the best of discrete, integrated, virtual, other and CPU devices that has a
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
multiples of 4 (`gpu.u4i8_job` traps otherwise). `Device.pipeline(msl, entry)` is a `GpuError` that starts `std.gpu.4`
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
