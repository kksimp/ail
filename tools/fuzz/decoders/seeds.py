#!/usr/bin/env python3
"""Writes small valid files of every format run.py fuzzes, under OUT/<kind>/.

Usage: python3 tools/fuzz/decoders/seeds.py OUT

Needs ffmpeg and Pillow (test oracles only); brotli, zstandard and the zstd tool are used
when present. Files from tests/data are copied in too.
"""
import glob, gzip, io, json, os, shutil, struct, subprocess, sys, tarfile, zlib

out = sys.argv[1]
ROOT = os.path.dirname(os.path.abspath(__file__)) + "/../../.."


def path(kind, name):
    os.makedirs(f"{out}/{kind}", exist_ok=True)
    return f"{out}/{kind}/{name}"


def put(kind, name, data):
    open(path(kind, name), "wb").write(data)


def ffmpeg(kind, name, *args):
    r = subprocess.run(["ffmpeg", "-v", "error", "-y", *args, path(kind, name)])
    if r.returncode != 0:
        print("no seed:", kind, name)


def images():
    from PIL import Image
    base = Image.new("RGBA", (37, 29))
    base.putdata([((x * 7) % 256, (y * 9) % 256, (x * y) % 256, 255 - x * 3) for y in range(29) for x in range(37)])
    rgb = base.convert("RGB")
    frames = [rgb, rgb.rotate(90, expand=False), rgb.transpose(0)]
    for mode in ["RGB", "RGBA", "L", "LA", "P", "1", "I;16"]:
        base.convert(mode).save(path("png", f"{mode.replace(';', '')}.png"))
    base.save(path("png", "anim.png"), save_all=True, append_images=[base.rotate(90)], duration=50)
    rgb.convert("P").save(path("gif", "one.gif"))
    frames[0].save(path("gif", "anim.gif"), save_all=True, append_images=frames[1:], duration=40, interlace=True)
    rgb.save(path("jpg", "base.jpg"), quality=80)
    rgb.save(path("jpg", "prog.jpg"), quality=80, progressive=True)
    rgb.save(path("jpg", "s444.jpg"), subsampling=0, restart_marker_blocks=2)
    rgb.convert("L").save(path("jpg", "gray.jpg"))
    rgb.convert("CMYK").save(path("jpg", "cmyk.jpg"))
    exif = Image.Exif()
    exif[0x0112] = 6
    rgb.save(path("jpg", "exif.jpg"), exif=exif)
    rgb.save(path("webp", "lossy.webp"), quality=70)
    base.save(path("webp", "alpha.webp"), quality=70)
    base.save(path("webp", "lossless.webp"), lossless=True)
    frames[0].save(path("webp", "anim.webp"), save_all=True, append_images=frames[1:], duration=40)
    base.save(path("avif", "alpha.avif"), quality=60)
    rgb.save(path("avif", "p420.avif"), quality=50, subsampling="4:2:0")


def audio_video():
    tone = ["-f", "lavfi", "-i", "sine=frequency=440:sample_rate=44100:duration=0.25"]
    two = tone + ["-f", "lavfi", "-i", "anoisesrc=d=0.25:r=44100:a=0.3", "-filter_complex", "amerge=inputs=2"]
    ffmpeg("wav", "s16.wav", *two, "-c:a", "pcm_s16le")
    ffmpeg("wav", "f32.wav", *tone, "-c:a", "pcm_f32le")
    ffmpeg("wav", "s24.wav", *two, "-c:a", "pcm_s24le")
    ffmpeg("flac", "stereo.flac", *two, "-c:a", "flac")
    ffmpeg("flac", "mono24.flac", *tone, "-sample_fmt", "s32", "-c:a", "flac")
    ffmpeg("ogg", "vorbis.ogg", *two, "-c:a", "libvorbis")
    ffmpeg("ogg", "opus.ogg", *two, "-ar", "48000", "-c:a", "libopus")
    ffmpeg("ogg", "flac.ogg", *two, "-c:a", "flac", "-f", "ogg")
    ffmpeg("aiff", "s16.aiff", *two, "-c:a", "pcm_s16be")
    ffmpeg("aiff", "f32.aifc", *tone, "-c:a", "pcm_f32be", "-f", "aiff")
    ffmpeg("aiff", "ulaw.aifc", *tone, "-c:a", "pcm_mulaw", "-f", "aiff")
    ffmpeg("alac", "s16.m4a", *two, "-c:a", "alac")
    ffmpeg("alac", "s24.m4a", *two, "-c:a", "alac", "-sample_fmt", "s32p")
    ffmpeg("mp3", "stereo.mp3", *two, "-b:a", "96k")
    ffmpeg("mp3", "low.mp3", *tone, "-ar", "16000", "-b:a", "32k")
    ffmpeg("aac", "s.aac", *two, "-c:a", "aac", "-f", "adts")
    ffmpeg("m4a", "s.m4a", *two, "-c:a", "aac", "-metadata", "title=hello")
    ffmpeg("mp4", "av.mp4", "-f", "lavfi", "-i", "testsrc=size=64x48:rate=10:duration=0.5", *tone,
           "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest")
    ffmpeg("webm", "v9.webm", "-f", "lavfi", "-i", "testsrc=size=64x48:rate=10:duration=0.5", *tone,
           "-c:v", "libvpx-vp9", "-c:a", "libopus", "-ar", "48000", "-shortest")
    # one VP9 frame each, for the frame decoder
    ffmpeg("vp9", "key.ivf", "-f", "lavfi", "-i", "testsrc=size=64x48:rate=10:duration=0.2", "-c:v", "libvpx-vp9", "-f", "ivf")
    ivf = path("vp9", "key.ivf")
    if os.path.exists(ivf):
        d = open(ivf, "rb").read()
        at, i = 32, 0
        while at + 12 <= len(d):
            n = struct.unpack("<I", d[at:at + 4])[0]
            put("vp9", f"frame{i}.vp9", d[at + 12:at + 12 + n])
            at += 12 + n
            i += 1
        os.remove(ivf)


def opus_packets():
    """The packets of Ogg Opus streams from ffmpeg, one file each (the decoder takes packets)."""
    n = 0
    for name, args in [("music", ["-b:a", "96k"]), ("voip", ["-b:a", "12k", "-application", "voip", "-ac", "1"]),
                       ("hybrid", ["-b:a", "24k", "-application", "voip", "-frame_duration", "20"])]:
        ogg = path("opus", name + ".ogg")
        ffmpeg("opus", name + ".ogg", "-f", "lavfi", "-i", "anoisesrc=d=0.2:r=48000:a=0.3", "-c:a", "libopus", *args)
        if not os.path.exists(ogg):
            continue
        d = open(ogg, "rb").read()
        at, packet, count = 0, b"", 0
        while at + 27 <= len(d):
            table = d[at + 27:at + 27 + d[at + 26]]
            body = at + 27 + len(table)
            for size in table:
                packet += d[body:body + size]
                body += size
                if size < 255:
                    # the first two packets are the id and comment headers
                    if count >= 2 and count < 6:
                        put("opus", f"{name}{n}.bin", packet)
                        n += 1
                    packet, count = b"", count + 1
            at = body
        os.remove(ogg)


def compressed():
    text = ("the quick brown fox jumps over the lazy dog. " * 40).encode() + bytes(range(256)) * 4
    put("gzip", "t.gz", gzip.compress(text, 9, mtime=0))
    put("gzip", "two.gz", gzip.compress(text[:100], 1, mtime=0) + gzip.compress(b"tail", mtime=0))
    put("zlib", "t.z", zlib.compress(text, 6))
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    put("deflate", "t.deflate", c.compress(text) + c.flush())
    c = zlib.compressobj(1, zlib.DEFLATED, -15, 8, zlib.Z_FIXED)
    put("deflate", "fixed.deflate", c.compress(text[:200]) + c.flush())
    if shutil.which("zstd"):
        for level in ["-1", "-19"]:
            put("zstd", f"t{level}.zst", subprocess.run(["zstd", "-q", level, "-c"], input=text, capture_output=True).stdout)
    for f in glob.glob(f"{ROOT}/tests/data/brotli/*.br"):
        shutil.copy(f, path("brotli", os.path.basename(f)))
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode="w", format=tarfile.PAX_FORMAT) as t:
        for name, data in [("a.txt", b"hello"), ("d/" + "n" * 130, text[:700])]:
            i = tarfile.TarInfo(name)
            i.size = len(data)
            t.addfile(i, io.BytesIO(data))
    put("tar", "p.tar", b.getvalue())
    put("tar", "p.tar.gz", gzip.compress(b.getvalue(), mtime=0))


def models():
    obj = "mtllib m\nnewmtl red\nKd 1 0 0\nusemtl red\no cube\n"
    for x in [0, 1]:
        for y in [0, 1]:
            for z in [0, 1]:
                obj += f"v {x} {y} {z}\n"
    obj += "vt 0 0\nvt 1 0\nvt 1 1\nvn 0 0 1\nf 1/1/1 2/2/1 4/3/1 3//1\nf -1 -2 -3\ng side\ns 1\nf 5 6 8 7\nl 1 2\n"
    put("obj", "cube.obj", obj.encode())
    from PIL import Image
    png = io.BytesIO()
    Image.new("RGB", (4, 4), (200, 10, 10)).save(png, "PNG")
    pos = struct.pack("<9f", 0, 0, 0, 1, 0, 0, 0, 1, 0)
    uv = struct.pack("<6f", 0, 0, 1, 0, 0, 1)
    idx = struct.pack("<3H", 0, 1, 2) + b"\0\0"
    img = png.getvalue()
    binary = pos + uv + idx + img + b"\0" * (-len(img) % 4)
    j = {
        "asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
        "nodes": [{"mesh": 0, "translation": [1, 2, 3], "rotation": [0, 0, 0, 1], "scale": [1, 1, 1], "children": [1]},
                  {"matrix": [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 1}, "indices": 2, "material": 0}]}],
        "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "baseColorFactor": [1, 1, 1, 1]}}],
        "textures": [{"source": 0}], "images": [{"bufferView": 3, "mimeType": "image/png"}],
        "buffers": [{"byteLength": len(binary)}],
        "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": 36, "byteStride": 12},
                        {"buffer": 0, "byteOffset": 36, "byteLength": 24},
                        {"buffer": 0, "byteOffset": 60, "byteLength": 6},
                        {"buffer": 0, "byteOffset": 68, "byteLength": len(img)}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
                      {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC2"},
                      {"bufferView": 2, "componentType": 5123, "count": 3, "type": "SCALAR"}],
    }
    t = json.dumps(j).encode()
    t += b" " * (-len(t) % 4)
    total = 12 + 8 + len(t) + 8 + len(binary)
    put("glb", "tri.glb", struct.pack("<4sII", b"glTF", 2, total) + struct.pack("<I4s", len(t), b"JSON") + t
        + struct.pack("<I4s", len(binary), b"BIN\0") + binary)
    head = json.dumps({"__metadata__": {"format": "pt"}, "w": {"dtype": "F32", "shape": [2, 3], "data_offsets": [0, 24]},
                       "b": {"dtype": "I64", "shape": [], "data_offsets": [24, 32]}}).encode()
    put("safetensors", "t.safetensors", struct.pack("<Q", len(head)) + head + bytes(32))

    def v(n):
        o = bytearray()
        while True:
            o.append((n & 127) | (128 if n > 127 else 0))
            n >>= 7
            if not n:
                return bytes(o)

    def f(num, val):
        if isinstance(val, int):
            return v(num << 3) + v(val)
        return v(num << 3 | 2) + v(len(val)) + val

    dims = f(1, f(1, f(1, 1) + f(1, 3)))
    vinfo = lambda name: f(1, name) + f(2, f(1, f(1, 1) + f(2, dims)))
    init = f(1, 2) + f(1, 3) + f(2, 1) + f(8, b"w") + f(9, struct.pack("<6f", *range(6)))
    node = f(1, b"x") + f(1, b"w") + f(2, b"y") + f(4, b"MatMul") + f(5, f(1, b"a") + f(3, 7) + f(20, 2))
    graph = f(1, node) + f(2, b"g") + f(5, init) + f(11, vinfo(b"x")) + f(12, vinfo(b"y"))
    put("onnx", "m.onnx", f(1, 8) + f(7, graph) + f(8, f(2, 17)))


def committed():
    for kind, pattern in [("m4a", "aac/*.m4a"), ("mp4", "aac/*.m4a"), ("aac", "aac/*.aac"), ("mp3", "mp3/*.mp3"),
                          ("jxl", "jxl/**/*.jxl"), ("avif", "avif/*.avif")]:
        for f in glob.glob(f"{ROOT}/tests/data/{pattern}", recursive=True):
            if not f.endswith(".ref.jxl") and "/bad/" not in f:
                shutil.copy(f, path(kind, "repo_" + os.path.basename(f)))


images()
audio_video()
opus_packets()
compressed()
models()
committed()
# std.audio.tags reads the tags of any audio file
for f in glob.glob(f"{out}/mp3/*") + glob.glob(f"{out}/flac/*") + glob.glob(f"{out}/m4a/*") + glob.glob(f"{out}/wav/*"):
    shutil.copy(f, path("tags", os.path.basename(f)))
