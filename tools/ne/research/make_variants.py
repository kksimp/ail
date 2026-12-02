# Neural Engine research for kksimp/ail#1956: Core ML programs in the forms the Neural Engine is said to prefer, so
# tools/ne/research/sweep.swift can ask MLComputePlan where each op runs and time it. Random weights (speed only).
# Shapes are Qwen2.5-1.5B's (hidden 1536, intermediate 8960, vocabulary 151,936). usage: make_variants.py OUT [ONLY]
import os, platform, sys
import numpy as np
import coremltools as ct
from coremltools.converters.mil import Builder as mb
from coremltools.converters.mil.mil import types

out = sys.argv[1]
only = sys.argv[2].split(",") if len(sys.argv) > 2 else None
macos = tuple(int(x) for x in (os.environ.get("AIL_NE_MACOS") or platform.mac_ver()[0] or "13.0").split(".")[:2])
T15 = macos >= (15, 0)
target = ct.target.macOS15 if T15 else (ct.target.macOS14 if macos >= (14, 0) else ct.target.macOS13)
print("macOS", platform.mac_ver()[0], "coremltools", ct.__version__, "target", target)
rng = np.random.RandomState(1)
H, I, V = 1536, 8960, 151936


def w(n_out, k):
    return (rng.randn(n_out, k) * 0.02).astype(np.float16)


def save(name, prog, quant=None):
    if only and name not in only:
        return
    path = f"{out}/{name}.mlpackage"
    if os.path.isdir(path):
        print("have", name)
        return
    m = ct.convert(prog, convert_to="mlprogram", compute_precision=ct.precision.FLOAT16, minimum_deployment_target=target)
    if quant == "pal4":
        cfg = ct.optimize.coreml.OptimizationConfig(
            global_config=ct.optimize.coreml.OpPalettizerConfig(mode="uniform", nbits=4, weight_threshold=2048)
        )
        m = ct.optimize.coreml.palettize_weights(m, cfg)
    elif quant == "pal4g" and T15:
        cfg = ct.optimize.coreml.OptimizationConfig(
            global_config=ct.optimize.coreml.OpPalettizerConfig(
                mode="uniform", nbits=4, granularity="per_grouped_channel", group_size=16, weight_threshold=2048
            )
        )
        m = ct.optimize.coreml.palettize_weights(m, cfg)
    elif quant == "int8":
        cfg = ct.optimize.coreml.OptimizationConfig(
            global_config=ct.optimize.coreml.OpLinearQuantizerConfig(mode="linear_symmetric", weight_threshold=2048)
        )
        m = ct.optimize.coreml.linear_quantize_weights(m, cfg)
    elif quant == "int4b" and T15:
        cfg = ct.optimize.coreml.OptimizationConfig(
            global_config=ct.optimize.coreml.OpLinearQuantizerConfig(
                mode="linear_symmetric", dtype="int4", granularity="per_block", block_size=32, weight_threshold=2048
            )
        )
        m = ct.optimize.coreml.linear_quantize_weights(m, cfg)
    elif quant in ("pal4g", "int4b"):
        print("skip", name, "(needs macOS 15)")
        return
    m.save(path)
    print("made", name)


def linear(n_out):
    W = w(n_out, H)

    @mb.program(input_specs=[mb.TensorSpec(shape=(1, H), dtype=types.fp16)], opset_version=target)
    def p(x):
        return mb.linear(x=x, weight=W, name="y")

    return p


def conv(n_out, s, chunks=1):
    # The layout of Apple's ml-ane-transformers: (batch, channels, 1, sequence), products as 1x1 convolutions.
    Ws = [w(n_out // chunks, H).reshape(n_out // chunks, H, 1, 1) for _ in range(chunks)]

    @mb.program(input_specs=[mb.TensorSpec(shape=(1, H, 1, s), dtype=types.fp16)], opset_version=target)
    def p(x):
        ys = [mb.conv(x=x, weight=Wc) for Wc in Ws]
        return mb.concat(values=ys, axis=1, name="y") if chunks > 1 else mb.identity(x=ys[0], name="y")

    return p


def layers(n, s):
    # n decoder layers without attention (the products, RMSNorm, SiLU and residuals), one prediction for all of them:
    # what one call costs when the work per call grows.
    P = []
    for _ in range(n):
        P.append({k: w(o, i).reshape(o, i, 1, 1) for k, o, i in (
            ("q", H, H), ("k", 256, H), ("v", 256, H), ("o", H, H), ("g", I, H), ("u", I, H), ("d", H, I))})

    @mb.program(input_specs=[mb.TensorSpec(shape=(1, H, 1, s), dtype=types.fp16)], opset_version=target)
    def p(x):
        h = x
        for L in P:
            n1 = mb.mul(x=h, y=mb.rsqrt(x=mb.add(x=mb.reduce_mean(x=mb.mul(x=h, y=h), axes=[1], keep_dims=True), y=np.float16(1e-6))))
            q = mb.conv(x=n1, weight=L["q"])
            k = mb.conv(x=n1, weight=L["k"])
            v = mb.conv(x=n1, weight=L["v"])
            a = mb.add(x=q, y=mb.reduce_sum(x=mb.add(x=k, y=v), axes=[1], keep_dims=True))
            h = mb.add(x=h, y=mb.conv(x=a, weight=L["o"]))
            n2 = mb.mul(x=h, y=mb.rsqrt(x=mb.add(x=mb.reduce_mean(x=mb.mul(x=h, y=h), axes=[1], keep_dims=True), y=np.float16(1e-6))))
            g = mb.conv(x=n2, weight=L["g"])
            u = mb.conv(x=n2, weight=L["u"])
            h = mb.add(x=h, y=mb.conv(x=mb.mul(x=mb.silu(x=g), y=u), weight=L["d"]))
        return mb.identity(x=h, name="y")

    return p


save("up_lin", linear(I))
save("up_conv", conv(I, 1))
for q in ("pal4", "pal4g", "int8", "int4b"):
    save(f"up_conv_{q}", conv(I, 1), q)
for s in (16, 64, 256):
    save(f"up_conv_s{s}", conv(I, s))
    save(f"up_conv_pal4_s{s}", conv(I, s), "pal4")
save("head_conv", conv(V, 1))
save("head_conv_c10", conv(V - V % 10, 1, 10))
save("head_conv_c10_pal4", conv(V - V % 10, 1, 10), "pal4")
save("layer1", layers(1, 1))
save("layer4", layers(4, 1))
save("layer4_pal4", layers(4, 1), "pal4")
save("layer4_s64", layers(4, 64))
