# Two fp16 linear layers as Core ML programs: 1536 -> 8960 and 1536 -> 151936 (random weights; speed only).
import sys, numpy as np, coremltools as ct
from coremltools.converters.mil import Builder as mb
from coremltools.converters.mil.mil import types

out = sys.argv[1]
for name, n_out in (("up", 8960), ("head", 151936)):
    k = 1536
    w = (np.random.RandomState(1).randn(n_out, k) * 0.02).astype(np.float16)

    @mb.program(input_specs=[mb.TensorSpec(shape=(1, k), dtype=types.fp16)])
    def prog(x):
        return mb.linear(x=x, weight=w, name="y")

    m = ct.convert(prog, convert_to="mlprogram", compute_precision=ct.precision.FLOAT16,
                   minimum_deployment_target=ct.target.macOS13)
    m.save(f"{out}/{name}.mlpackage")
    print("made", name, n_out, "x", k)
