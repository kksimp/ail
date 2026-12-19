# Standard library: `std.onnx`

Chapter key: `std`

> **Status:** Drafted. Implemented in AIL (`std/onnx/onnx.ail`). Rule numbers provisional until the integrator
> confirms them.

Reading ONNX model files. `load` and `decode` give the model's graph: its nodes in file order with their
attributes, its initializers by name with their elements as little-endian bytes, and the names of its inputs
and outputs. The module reads a model; it does not run one. It is written over `std.protobuf`, and every
function but `load` is pure (`eff.infer.1`). Tensors whose data is in another file (external data), string
tensors and subgraph attributes are not read.

## The module

**std.onnx.1** — `use std.onnx` provides `load(path)`, `decode(b)`, `elem_size(dtype)`, the types `Graph`,
`Node`, `Attr`, `OnnxTensor`, `OnnxError` and `OnnxKind`, and the methods below. `load(path)` reads the file
and decodes it; a file that cannot be read is an `OnnxError` of kind `Io`.

**std.onnx.2** — `decode(b)` reads the ModelProto bytes `b` and gives its `Graph`: `name`, `nodes` in file
order, `inits` (the initializers, `Map[str, OnnxTensor]` by name), `inputs` (the graph inputs that are not
initializers), `outputs`, and `opset` (the version of the default domain's operator set, 0 when the file names
none).

**std.onnx.3** — An `OnnxTensor` has `name`, `dims List[int]`, `dtype int` (ONNX `TensorProto.DataType`: 1
f32, 2 u8, 3 i8, 4 u16, 5 i16, 6 i32, 7 i64, 9 bool, 10 f16, 11 f64, 12 u32, 13 u64, 16 bf16) and `raw
bytes`: the elements little-endian, row-major, `elem_size(dtype)` bytes each, whichever field the file kept
them in (`raw_data`, or `float_data`, `int32_data`, `int64_data`, `double_data`, `uint64_data`, where 16- and
8-bit elements sit in `int32_data`). `count()` is the product of the dims (1 for a scalar). `elem_size` is 0
for a type this module does not read; for the others, `raw.len()` is `count() * elem_size(dtype)`.

```ail rules=std.onnx.1,std.onnx.2,std.onnx.3
use std.onnx
use std.protobuf

fn main() !
    mut t := protobuf.new_message()
    t.add_packed_ints(1, [2])
    t.add_varint(2, 1)
    t.add_packed_floats(4, [0.5, -2.0])
    t.add_str(8, "w")
    mut g := protobuf.new_message()
    g.add_message(5, t)
    mut m := protobuf.new_message()
    m.add_message(7, g)
    graph := onnx.decode(protobuf.encode(m))?
    w := graph.inits.get("w") else return
    print("{w.dims} {w.count()} {w.raw.len()}")   # [2] 2 8
    print(onnx.elem_size(10))                     # 2
```

**std.onnx.4** — A `Node` has `name`, `op` (the operator type), `domain` (`""` for the default domain), `ins`
and `outs` (value names in order; `""` is an omitted optional input) and `attrs Map[str, Attr]`.

**std.onnx.5** — An `Attr` is `Int(n)`, `Float(x)`, `Str(s)`, `Ints(xs)`, `Floats(xs)`, `Strs(xs)`, `Const(t
OnnxTensor)`, or `Other(kind)` for a graph or a list of tensors or graphs, by its `AttributeProto.type`.
`n.attr_int(name)`, `attr_float`, `attr_str`, `attr_ints` and `attr_floats` give the attribute when it is
present with that type, and `none` otherwise.

```ail rules=std.onnx.4,std.onnx.5
use std.onnx
use std.protobuf

fn main() !
    mut a := protobuf.new_message()
    a.add_str(1, "axis")
    a.add_varint(3, -1)
    a.add_varint(20, 2)
    mut n := protobuf.new_message()
    n.add_str(1, "x")
    n.add_str(2, "y")
    n.add_str(4, "Softmax")
    n.add_message(5, a)
    mut g := protobuf.new_message()
    g.add_message(1, n)
    mut m := protobuf.new_message()
    m.add_message(7, g)
    graph := onnx.decode(protobuf.encode(m))?
    s := graph.nodes[0]
    print("{s.op} {s.ins} {s.attr_int("axis")} {s.attr_float("axis")}")   # Softmax ["x"] -1 none
```

**std.onnx.6** — `t.floats()` gives the elements as `float`, each exactly: f32, f16, bf16 and f64 as they are,
integer and bool types converted. `t.ints()` gives the elements of an integer or bool tensor as `int` (u64
as the 64-bit pattern); a floating-point tensor is an `OnnxError` of kind `BadTensor`.

**std.onnx.7** — `g.init(name)` is the initializer `name`, or, when a `Cast` node's output is `name` and its
input an initializer, that initializer (half-precision exports keep weights as f16 behind a `Cast`); `none`
otherwise. `g.producer(name)` is the node whose outputs include `name`.

**std.onnx.8** — Every failure is an `OnnxError` with `kind OnnxKind` and `why str`: `NotOnnx` (the bytes are
not a ModelProto, or a field has the wrong wire type), `NoGraph`, `External` (a tensor's data is in another
file), `BadTensor` (`raw` does not hold `count()` elements of its type, or `ints()` of a floating-point
tensor) and `Io`.

```ail rules=std.onnx.6,std.onnx.7,std.onnx.8
use std.onnx
use std.protobuf

fn main() !
    mut t := protobuf.new_message()
    t.add_packed_ints(1, [2])
    t.add_varint(2, 10)
    t.add_bytes(9, bytes.from_list([0x00.to_u8(), 0x3c.to_u8(), 0x00.to_u8(), 0xc0.to_u8()]))
    t.add_str(8, "w16")
    mut c := protobuf.new_message()
    c.add_str(1, "w16")
    c.add_str(2, "w")
    c.add_str(4, "Cast")
    mut g := protobuf.new_message()
    g.add_message(1, c)
    g.add_message(5, t)
    mut m := protobuf.new_message()
    m.add_message(7, g)
    graph := onnx.decode(protobuf.encode(m))?
    w := graph.init("w") else return
    print(w.floats()?)                            # [1.0, -2.0]
    bad := onnx.decode(b"\xff") else err
        print(err.kind)                           # onnx.OnnxKind.NotOnnx
        return
    print(bad.nodes.len())
```

## Rejected alternatives

- **Elements as `List[float]` in the tensor.** A model's weights are often half precision and hundreds of
  megabytes; widening every one to `float` at load would quadruple memory. `raw` keeps the file's bytes, which
  `bytes` reads in place (`f16s_le`, `scores32_f32` and friends), and `floats()` converts on request.
- **Typed fields kept as the file stored them** (`float_data` and the others as separate lists). Every reader
  would then handle five layouts; converting once to `raw` gives one.
- **A runtime that executes the graph.** Out of scope for a reader; the programs that use it (model runners)
  pick their own kernels per operator.
