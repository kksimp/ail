#!/usr/bin/env python3
"""Type-checks the Metal source of std/gfx3d/metal.ail with clang, so that a clash of
names or types fails the gate on a machine with no Metal compiler. A stand-in for
<metal_stdlib> declares just what the shaders use; the Mac's compiler has the last word."""

import contextlib
import io
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent

STUB = r"""
#pragma clang diagnostic ignored "-Wunknown-attributes"
typedef unsigned int uint;
typedef unsigned short ushort;
#define VECTOR(T, N) typedef T T##N __attribute__((ext_vector_type(N)))
VECTOR(float, 2); VECTOR(float, 3); VECTOR(float, 4);
VECTOR(uint, 2); VECTOR(uint, 4); VECTOR(int, 2); VECTOR(int, 3); VECTOR(int, 4);
struct packed_float2 { float v[2]; operator float2() const; };
struct packed_float3 { float v[3]; operator float3() const; };
struct float4x4 { float4 c[4]; float4x4(); float4x4(float4, float4, float4, float4); float4 operator[](int) const; };
// C++ has no `float3(x, y, z)` for a vector type: `shaders` renames such calls to these.
float2 make_float2(float, float); float2 make_float2(float2); float2 make_float2(packed_float2);
float3 make_float3(float); float3 make_float3(float, float, float);
float3 make_float3(float3); float3 make_float3(packed_float3);
float4 make_float4(float); float4 make_float4(float, float, float, float);
float4 make_float4(float2, float, float); float4 make_float4(float3, float);
uint2 make_uint2(int, int); uint2 make_uint2(float2);
float4 operator*(float4x4, float4);
float4x4 operator*(float4x4, float4x4);
#define device
#define constant const
#define thread
#define vertex
#define fragment
#define kernel
#define threadgroup
namespace filter { constexpr int linear = 0; constexpr int nearest = 1; }
namespace coord { constexpr int normalized = 0; }
namespace address { constexpr int clamp_to_edge = 0; constexpr int repeat = 1; }
namespace mip_filter { constexpr int linear = 0; }
struct sampler { sampler() = default; constexpr sampler(int, int) {} constexpr sampler(int, int, int) {} };
struct level { level(float); };
struct gradient2d { gradient2d(float2, float2); };
template <class T> struct texture2d { float4 sample(sampler, float2) const; float4 sample(sampler, float2, level) const; float4 sample(sampler, float2, gradient2d) const; float4 read(uint2) const; uint get_width() const; uint get_height() const; };
template <class T> struct depth2d { float read(uint2) const; float4 gather(sampler, float2) const; uint get_width() const; uint get_height() const; };
template <class T> struct texturecube { float4 sample(sampler, float3, level) const; };
template <class T> struct texture3d { float4 sample(sampler, float3, level) const; };
template <class T> struct depth2d_ms { float read(uint2, uint) const; };
template <class T> struct texture2d_array { float4 read(uint2, uint) const; float4 sample(sampler, float2, uint, level) const; };
template <class T> struct texture2d_ms { float4 read(uint2, uint) const; };
void discard_fragment();
float dot(float2, float2); float dot(float3, float3); float dot(float4, float4);
float length(float2); float length(float3);
float3 normalize(float3); float3 cross(float3, float3);
float3 dfdx(float3); float3 dfdy(float3); float2 dfdx(float2); float2 dfdy(float2);
float max(float, float); float min(float, float); int clamp(int, int, int);
float2 max(float2, float2); float2 min(float2, float2); float2 abs(float2); float2 exp(float2); float3 exp(float3); float4 mix(float4, float4, float);
float sign(float); float saturate(float); float fwidth(float); float pow(float, float); float exp(float); float exp2(float); float smoothstep(float, float, float);
float3 saturate(float3);
float2 pow(float2, float2); float3 pow(float3, float3); float3 log2(float3); float3 exp2(float3); float3 abs(float3); float3 min(float3, float3);
float3 select(float3, float3, int3);
float mix(float, float, float); float3 mix(float3, float3, float); float4 mix(float4, float4, float);
// What a shader's own function may call (std.gfx3d.41).
template <class T> T as_type(uint);
float sin(float); float cos(float); float tan(float); float atan(float); float acos(float); float sqrt(float); float abs(float);
float floor(float); float2 floor(float2); float fract(float); float ceil(float); float log(float); float log2(float); float atan2(float, float);
float2 floor(float2); float3 floor(float3); float2 abs(float2); float3 abs(float3);
float2 min(float2, float2); float2 max(float2, float2); float3 min(float3, float3);
float2 select(float2, float2, int2); float3 select(float3, float3, int3);
// What the grass works out once a blade (ADR 1884).
template <class T> uint as_type(float); float3 make_float3(float2, float); float3 make_float3(float, float2);
uint pack_float_to_snorm2x16(float2); float2 unpack_snorm2x16_to_float(uint);
uint pack_float_to_unorm2x16(float2); float2 unpack_unorm2x16_to_float(uint);
struct atomic_uint { uint n; }; constexpr int memory_order_relaxed = 0;
uint atomic_fetch_or_explicit(atomic_uint*, uint, int); uint atomic_load_explicit(atomic_uint*, int);
void atomic_store_explicit(atomic_uint*, uint, int); uint popcount(uint);
enum class mem_flags { mem_threadgroup }; void threadgroup_barrier(mem_flags);
float3 max(float3, float3); float4 max(float4, float4); float4 min(float4, float4); float3 clamp(float3, float3, float3); float2 clamp(float2, float, float); float2 clamp(float2, float2, float2);
"""


def shaders(path):
    text = path.read_text()
    if path.suffix == ".metal":
        # A source a program built, as `tools/job3d/spirv.ail` writes one.
        return prepared(text, 1, path)
    found = re.search(r'^SHADERS := """\n(.*?)\n    """$', text, re.M | re.S)
    if not found:
        sys.exit(f"{path}: no SHADERS string found")
    # Line 1 of the result is the string's first line in the .ail file.
    line = text[: found.start(1)].count("\n") + 1
    return prepared(found.group(1).replace("\\{", "{"), line, path.relative_to(ROOT))


def prepared(body, line, path):
    body = body.replace("#include <metal_stdlib>", "").replace("using namespace metal;", "")
    body = re.sub(r"\b(float[234]|uint2)\(", r"make_\1(", body)
    # The attribute, which has the name of the address space.
    body = re.sub(r"\s*\[\[threadgroup\(\d+\)\]\]", "", body)
    # A function constant has its value from the pipeline: any value will do here, as only the types are checked.
    body = re.sub(r"\[\[function_constant\(\d+\)\]\];", "= -1;", body)
    return f'#line {line} "{path}"\n{body}\n'


def check(clang, path):
    source = STUB + shaders(pathlib.Path(path))
    done = subprocess.run(
        # A name declared again inside its own block hides the outer one, which then keeps its first value: no error, and a
        # wrong picture (a material mirrored nothing of its surroundings).
        [clang, "-x", "c++", "-std=c++17", "-fsyntax-only", "-Werror=shadow", "-"],
        input=source,
        text=True,
        capture_output=True,
    )
    if done.returncode != 0:
        print(done.stderr.strip())
        return 1
    return 0


def built(clang):
    """The sources as the renderer puts them together (`metal.library_source`,
    `metal.shader_source`): a function pasted twice only shows there."""
    with tempfile.TemporaryDirectory() as out:
        done = subprocess.run(
            [str(ROOT / "ail"), "run", "tools/job3d/spirv.ail", out],
            cwd=ROOT,
            text=True,
            capture_output=True,
        )
        if done.returncode != 0:
            print(f"check-msl: tools/job3d/spirv.ail failed:\n{done.stdout}{done.stderr}".strip())
            return 1
        found = sorted(pathlib.Path(out).glob("*.metal"))
        if not found:
            print("check-msl: tools/job3d/spirv.ail wrote no .metal file")
            return 1
        return max([named(pathlib.Path(out))] + [check(clang, path) for path in found])


def named(out):
    """Whether each pipeline asks for its shader in a library that has it: one
    in another library fails only on a Mac."""
    text = (ROOT / "std/gfx3d/metal.ail").read_text()
    wrong = 0
    for library, name in re.findall(r'self\.(library|whole|passes),\s*"(\w+)"', text):
        if not re.search(rf"\b{name}\(", (out / f"gfx3d_{library}.metal").read_text()):
            print(f"std/gfx3d/metal.ail: no `{name}` in the library `{library}`")
            wrong = 1
    return max(wrong, kept(text), waits(text))


def waits(text):
    """Whether a vertex function reads a texture that is not known to. One that a picture draws and its main pass's points
    read holds back all the points of the pass until it is drawn, behind the picture before (ADR 1884): on Apple's chips
    the points then no longer run beside the pixels of the picture before. Those here read the cover over rain and
    snow, which the picture before drew (ADR 1882)."""
    known = {"rain_v", "splash_v"}
    wrong = 0
    for name, taken in re.findall(r"^    vertex \w+ (\w+)\((.*?)\) \\\{", text, re.M | re.S):
        # A texture that is there only in the copies of `grass_v`.
        textures = re.findall(r"\[\[texture\(\d+\)(?!, function_constant\(grass_covered\))", taken)
        if textures and name not in known:
            print(f"std/gfx3d/metal.ail: the points of `{name}` read a texture; see ADR 1884")
            wrong = 1
    return wrong


def kept(text):
    """Whether what the Metal renderer keeps for each size of picture is set aside, taken up and let go in full: a picture
    left out is drawn on at the wrong size or never released, and that shows only on a Mac."""
    wrong = 0

    def part(start):
        at = text.index(f"\n{start}") + 1
        return re.split(r"\n(?=\S)", text[at:])[0]

    def told(ok, what):
        nonlocal wrong
        if not ok:
            print(f"std/gfx3d/metal.ail: {what}")
            wrong = 1

    fields = re.findall(r"^    (\w+) (int|List\[int\]) =", part("struct Sized"), re.M)
    told(fields, "`Sized` has no fields")
    for name, _ in fields:
        told(re.search(rf"\b{name}: self\.{name}\b", part("fn Metal.stowed(")), f"`Metal.stowed` leaves out `{name}`")
        told(re.search(rf"self\.{name} = set\.{name}\b", part("fn Metal.take_up(")), f"`Metal.take_up` leaves out `{name}`")
        if name not in ("w", "h") and not name.endswith(("_size", "_sizes")):
            told(re.search(rf"self\.{name}\b", part("fn Sized.pictures(")), f"`Sized.pictures` leaves out `{name}`")
    # What outlives its size is cleared with it.
    cleared = part("fn Metal.let_go(")
    for name in re.findall(r"^    (\w+_read\w*) int =", part("struct Aside"), re.M):
        told(len(re.findall(rf"self\.{name}( = 0$|[,\]])", cleared, re.M)) == 2, f"`Metal.let_go` does not clear `{name}`")
    return wrong


def effects(gfx3d, render, metal, spirv):
    """Whether the lists of the mesh shader's effects agree: a bit each, all in `EXTRA_ALL`, a name each, and each asked
    for by both renderers' shaders, on Metal in the word that holds its bit (ADR 1896)."""
    wrong = 0

    def told(ok, what):
        nonlocal wrong
        if not ok:
            print(f"std/gfx3d: {what}")
            wrong = 1

    bits = {name: int(value) for name, value in re.findall(r"^pub (EXTRA_\w+) := (\d+)$", gfx3d, re.M)}
    told(len(bits) > 0, "no effects found")
    for name, value in bits.items():
        told(value.bit_count() == 1 and value.bit_length() <= 63, f"`{name}` is not one bit from 0 to 62")
    told(len(set(bits.values())) == len(bits), "two effects have one bit")
    summed = re.search(r"^pub EXTRA_ALL := (\w+(?:\n    \+ \w+)*)$", gfx3d, re.M)
    told(summed and sorted(re.findall(r"\w+", summed[1])) == sorted(bits), "`EXTRA_ALL` is not each effect once")
    names = re.search(r"^LATE_NAMES := \[\n(.*?)^\]", render, re.M | re.S)
    told(
        names and names[1].count("\n") == max(value.bit_length() for value in bits.values()),
        "`LATE_NAMES` has not a name for each bit",
    )
    asked = 1 << 31 if "fx_set < 0" in metal else 0
    for word, literal in re.findall(r"\((fx_set|fx_more) & (\d+)\)", metal):
        asked |= int(literal) << (32 if word == "fx_more" else 0)
    told(asked & ~sum(bits.values()) == 0, f"Metal's shaders ask for bits that are no effect: {asked & ~sum(bits.values())}")
    for name, value in bits.items():
        # A solid item with no cut-off has its own pipeline on Metal; only Metal has a shader without the walls.
        told(asked & value or name == "EXTRA_CUTOUTS", f"Metal's shaders do not ask for `{name}`")
        told(f"gfx3d.{name}" in spirv or name == "EXTRA_WALLS", f"Vulkan's shaders do not ask for `{name}`")
    return wrong


def effects_told():
    """`effects` on the sources, and on copies with a mistake each, which it has to find."""
    files = [(ROOT / f"std/gfx3d/{name}.ail").read_text() for name in ("gfx3d", "render", "metal", "spirv")]
    if effects(*files):
        return 1
    # An effect in the upper word is found there, and not in the lower.
    up = [text.replace("EXTRA_SNOW := 1073741824", f"EXTRA_SNOW := {1 << 62}") for text in files]
    up[1] = up[1].replace('    "snow",\n', '    "none",\n').replace(
        '    "a sky picture with live light",\n',
        '    "a sky picture with live light",\n' + '    "none",\n' * 26 + '    "snow",\n'
    )
    right = up[2].replace("fx_set & 1073741824", "fx_more & 1073741824")
    with contextlib.redirect_stdout(io.StringIO()):
        found = [
            effects(up[0], up[1], right, up[3]) == 0,
            effects(*up) == 1,
            effects(files[0].replace("    + EXTRA_FOG\n", ""), *files[1:]) == 1,
            effects(files[0], files[1].replace('    "fog",\n', ""), *files[2:]) == 1,
        ]
    if not all(found):
        print(f"check-msl: the check of the effects finds {found}, not all true")
        return 1
    return 0


def main():
    if effects_told():
        return 1
    clang = shutil.which("clang++")
    if clang is None:
        print("check-msl: clang++ not found; skipping")
        return 0
    if len(sys.argv) > 1:
        return check(clang, sys.argv[1])
    return max(check(clang, ROOT / "std/gfx3d/metal.ail"), built(clang))


if __name__ == "__main__":
    sys.exit(main())
