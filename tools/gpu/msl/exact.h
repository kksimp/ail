// The gated activations of the mixture-of-experts feed-forward (std.gpu.62), for experts.h, expertss.h and gemmx.h's MX_MOE.
#include <metal_stdlib>
using namespace metal;

// The activation of an expert's gate `g` and up `u`: `act` 0 SiLU, 1 GELU in its tanh form, 4 ReLU, 5 the SiLU of 1.702 g with
// g at most 7, times u between -7 and 7 plus 1.
static inline float ex_act(int act, float g, float u) {
    if (act == 1) return 0.5f * g * (1.0f + precise::tanh(0.7978845608028654f * (g + 0.044715f * g * g * g))) * u;
    if (act == 4) return (g > 0.0f ? g : 0.0f) * u;
    if (act == 5) {
        float x = g > 7.0f ? 7.0f : g;
        float y = u > 7.0f ? 7.0f : u < -7.0f ? -7.0f : u;
        return x / (1.0f + exp(-1.702f * x)) * (y + 1.0f);
    }
    return g / (1.0f + exp(-g)) * u;
}
