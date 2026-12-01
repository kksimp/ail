# Standard library: `std.neural`

Chapter key: `std`

> **Status:** Experimental (ADR 1451, kksimp/ail#1956). The Apple Neural Engine through Core ML, written in AIL over the
> Objective-C runtime. Writing a model works on every host; compiling, loading and running one is macOS only.

Apple gives no public interface to the Neural Engine. The only way in is Core ML, which runs a compiled model on the
compute units a program allows and decides itself which unit runs each op. `std.neural` writes Core ML models (ML
programs: a MIL program in protobuf with its weights in one blob file) from AIL, and compiles, loads and runs them.
Results are half precision and are not the CPU's bits. What runs on the Neural Engine, measured on an M2 with Core ML's
compute plan (ADR 1451): products written as 1x1 convolutions (`conv`) on `[1, channels, 1, tokens]` tensors, with
half-precision or palettized weights; `linear` and `matmul` stay on the CPU, and blockwise 4-bit weights are expanded on
the CPU.

**std.neural.1** — Failures to write, compile, load or run a model are a `NeuralError` whose `why` starts with the rule
that failed. A malformed program (a shape that does not fit, a wrong byte count) is a run-time trap naming its rule,
since it is a bug in the program that builds it. *(ADR 1451)*

**std.neural.2** — `program() Program` is an empty program for macOS 15 and later (Core ML opset `CoreML8`);
`program_for(macos)` one for macOS 13, 14 or 15, and any other number traps. Every method that adds an op takes the
program `mut` and returns the op's result, a `Val` with its `name`, `shape` and element type `dt` (`DType.F16` or
`DType.F32`). Names are made unique by the program. *(ADR 1451)*

**std.neural.3** — `p.input(name, shape)` declares an input of half precision, `p.input_of(name, shape, dt)` one of
`dt`; a dimension below 1 traps. `p.output(name, v)` makes `v` the output `name`. `p.spec() bytes` is the protobuf
`Model` of the program (specification version `macos - 6`), and it traps without an input and an output.
`p.save(dir) ! NeuralError` writes the package `dir` (`Manifest.json`, `Data/com.apple.CoreML/model.mlmodel` and
`weights/weight.bin`), replacing the files of one there. *(ADR 1451)*

```ail rules=std.neural.1,std.neural.2,std.neural.3,std.neural.4,std.neural.7,std.neural.8,std.neural.9
use std.neural

fn main()
    mut w := List[u8]()
    for i in 0..8 * 4
        w.push_f16_le((i % 5).to_float() / 4.0)
    mut p := neural.program()
    x := p.input("x", [1, 4, 1, 1])
    y := p.conv(x, p.weight_f16(bytes.from_list(w), [8, 4, 1, 1]))
    p.output("y", p.silu(p.add(y, p.scalar(1.0, neural.DType.F16))))
    print(y.shape)                         # [1, 8, 1, 1]
    print(p.spec().len() > 0)              # true
```

**std.neural.4** — `p.weight_f16(data, shape)` is a constant weight from `data`, its elements little-endian `f16` in
row-major order (`List[u8].push_f16_le`); a length other than two bytes an element traps. `p.scalar(x, dt)` is a scalar
constant of `dt` for arithmetic with tensors of that type. *(ADR 1451)*

**std.neural.5** — `p.weight_blockwise(data, bits, signed, scales, offsets, shape, blocks)` is a weight of `bits`-bit
integers (4 or 8, signed or not) cut in blocks of `blocks[i]` elements along axis `i`; an element of block `b` is
`scales[b] * (q - offsets[b])` in half precision. `data` packs two 4-bit integers a byte, the first in the low nibble;
`scales` and `offsets` hold one `f16` a block, blocks in row-major order, and `offsets` may be empty. A block size that
does not divide its dimension, a wrong byte count or a program for macOS before 15 traps. Core ML expands these
weights on the CPU. *(ADR 1451)*

**std.neural.6** — `p.weight_palette(indices, bits, tables, shape, blocks)` is a palettized weight: each element is a
`bits`-bit index (1, 2, 4 or 8) into a table of `2 ** bits` half-precision values shared by the elements of one block
(`blocks[i]` along axis `i`). `indices` packs the indices in row-major order, the first in the lowest bits of a byte;
`tables` holds one table a block, in row-major order. With 4 bits and blocks `[1, 32, 1, 1]` a table holds the sixteen
values of one llama.cpp `Q4_0`, `Q4_1` or `Q4_K` block. The checks are those of std.neural.5. *(ADR 1451)*

**std.neural.7** — `add`, `sub`, `mul`, `div` and `maximum` are elementwise with numpy broadcasting; operands of two
element types, or shapes that do not broadcast, trap. *(ADR 1451)*

**std.neural.8** — `silu`, `sigmoid`, `exp`, `sqrt`, `rsqrt`, `tanh` and `abs` are elementwise; `softmax(x, axis)` normalizes
along `axis` (negative counts from the end); `reduce_sum`, `reduce_mean` and `reduce_max` reduce over `axes`, which are
kept with size 1; `argmax(x, axis)` is the index of the largest element along `axis`, kept with size 1, as `I32`; `rms_norm(x, gamma, axis, eps)` is `x / sqrt(mean(x * x) + eps) * gamma` along `axis`, written with
those ops after dividing `x` (and `eps` with it) by `max(1, max |x|)`, so the squares stay within half precision. *(ADR 1451)*

**std.neural.9** — `conv(x, w)` is a 1x1 convolution of `x` `[B, K, H, W]` with `w` `[N, K, 1, 1]`, giving
`[B, N, H, W]`: the form of a product the Neural Engine runs. `linear(x, w)` multiplies `[..., K]` by `w` `[N, K]`;
`matmul(x, y, tx, ty)` is a batched product of the last two dimensions, either transposed first. `concat(xs, axis)`,
`reshape(x, shape)`, `transpose(x, perm)`, `slice(x, begin, end)` (`end` exclusive) and `cast(x, dt)` move data.
Shapes that do not fit trap. *(ADR 1451)*

**std.neural.10** — `available()` is true on macOS with CoreML.framework. `compile(package, out) ! NeuralError`
compiles a package into the compiled model directory `out` (`.mlmodelc`), replacing it. `load(path, units) Model !
NeuralError` loads a compiled model, or compiles a package into a temporary directory first, for `units`:
`Units.Cpu`, `Units.Gpu` (CPU and GPU), `Units.NeuralEngine` (CPU and Neural Engine) or `Units.All`. `m.run() !
NeuralError` runs the model on what its input buffers hold and leaves the results in its output buffers, waiting for
it; Core ML writes each output into the model's buffer. `m.units()` is the
setting it was loaded for; `m.release()` frees the model and its buffers. Elsewhere than macOS each fails with a
`NeuralError` that starts `std.neural.10`. *(ADR 1451)*

**std.neural.11** — A loaded model's `inputs` and `outputs` are `Feature` buffers in name order, each with the model's
`name`, `shape` and `dt`, zeroed at load; `m.input(name)` and `m.output(name)` find one and trap on a missing name.
`f.len()` is the element count; `f.write(xs)` stores `float`s rounded to the element type and `f.read()` returns them;
`f.write_bytes(b)` and `f.read_bytes()` move the raw little-endian elements; `f.copy_from(g)` copies another
buffer's elements, such as one model's output into the next model's input, and `f.copy_part(at, g, from, n)`
`n` of them from element `from` to element `at`. A count, range or type that does not match traps.
*(ADR 1451)*

```ail rules=std.neural.10,std.neural.11 norun
use std.neural

fn main() ! neural.NeuralError
    m := neural.load("up.mlmodelc", neural.Units.NeuralEngine)?
    x := m.input("x")
    x.write([0.5 for _ in 0..x.len()])
    m.run()?
    print(m.output("y").read()[0])
    m.release()
```

**std.neural.12** — Compiling, loading or running a model, and `available()`, reach Core ML, which uses the `accel`
capability (`eff.cap.2`): `--deny accel` refuses a program that calls them, at compile time.
Writing a model does not. *(ADR 1451)*

**std.neural.13** — `p.state(name, shape)` declares a half-precision state of a macOS 15 program: a tensor the model
keeps from one run to the next, such as a key/value cache. `p.read_state(s)` is its value and `p.write_state(s, v)`
replaces it with `v` of the same shape. `DType.I32` is a 32-bit integer element type for inputs such as a position:
`p.int_tensor(xs)` is a constant 1-D one, `f.write_ints(xs)` fills an input of it and `f.read_ints()` reads an output. `p.slice_update(x, update, begin,
end)` is `x` with the part from `begin` to `end` (1-D `I32` tensors, one entry a dimension, which may come from inputs)
replaced by `update`. A loaded model with states keeps them between runs, zeroed at load; `m.reset()` zeroes them
again. A state in an older program, or a state from another program, traps. *(ADR 1451)*

```ail rules=std.neural.13
use std.neural

fn main()
    mut p := neural.program()
    x := p.input("x", [1, 4])
    pos := p.input_of("pos", [1], neural.DType.I32)
    cache := p.state("cache", [8, 4])
    b := p.concat([pos, p.int_tensor([0])], 0)
    e := p.concat([p.add(pos, p.int_tensor([1])), p.int_tensor([4])], 0)
    c := p.slice_update(p.read_state(cache), x, b, e)
    p.write_state(cache, c)
    p.output("y", p.reduce_sum(c, [0]))
    print(c.shape)                         # [8, 4]
```

Rules std.neural.14 to std.neural.20 are reserved.
