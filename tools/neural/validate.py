# Checks an .mlpackage written by std.neural (ADR 1451) without a Mac: coremltools' own MIL reader loads it (type checks
# every op, reads every blob, expands every quantized weight), then the program is serialized again with no passes and
# each op's inputs are compared with ours. usage: python3 -I validate.py PKG.mlpackage (exit 1 on a missing input)
import sys, numpy as np
import coremltools as ct
from coremltools.converters.mil.frontend.milproto.load import load
pkg = sys.argv[1]
m = ct.models.MLModel(pkg, skip_model_load=True)
spec = m.get_spec()
prog = load(spec, specification_version=spec.specificationVersion, file_weights_dir=pkg + "/Data/com.apple.CoreML/weights")
f = prog.functions["main"]
print("loaded:", len(f.operations), "ops; outputs", [ (o.name, o.shape, o.dtype.__name__) for o in f.outputs])
for op in f.operations:
    if op.op_type.startswith("constexpr"):
        v = op.materialized_val_inference()
        v = v[0] if isinstance(v, tuple) else v
        print(op.op_type, op.name, v.shape, v.dtype, "first", v.reshape(-1)[:4])
# Core ML's own parser needs every input that coremltools writes with a default (rsqrt's epsilon, linear's bias...):
# serialize the loaded program again with no passes and compare each op's input names with ours.
m2 = ct.convert(prog, convert_to="mlprogram", minimum_deployment_target=ct.target.macOS15, pass_pipeline=ct.PassPipeline.EMPTY)
def ops_of(sp):
    out = {}
    for b in sp.mlProgram.functions["main"].block_specializations.values():
        for o in b.operations:
            key = o.outputs[0].name if o.outputs else o.type + str(len(out))
            out[key] = (o.type, set(o.inputs.keys()))
    return out
ours, theirs = ops_of(spec), ops_of(m2.get_spec())
missing = sorted({f"{t}.{k}" for n, (t, ks) in ours.items() if n in theirs for k in theirs[n][1] - ks})
print("missing inputs:", missing or "none")
sys.exit(1 if missing else 0)
