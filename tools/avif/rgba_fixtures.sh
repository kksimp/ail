#!/usr/bin/env bash
# Rewrites tests/data/avif/*.avif and tests/cases/std_avif_decode.out. The files come from three
# writers: Pillow (libavif with libaom: 4:2:0, odd size, 4:4:4, limited range, monochrome, alpha,
# premultiplied alpha), FFmpeg's AVIF muxer (10 and 12 bits, BT.709, BT.2020, FCC, SMPTE 240M,
# identity matrix) and libavif's avifenc (grids, 10-bit alpha). The expected output is libavif's
# avifdec on the same files, through tools/avif/rgba_golden.py.
#
# avifdec is built here from libavif v1.1.1 with its own dav1d and libaom and without libyuv, so it
# converts YUV to RGB with its reference code; a libavif with libyuv (Pillow's, for one) rounds
# differently by up to 2. The build goes to $AVIF_BUILD (default /tmp/libavif-ail) and is reused.
# Needs git, cmake, ninja, meson, nasm, a C compiler, Python with Pillow, ffmpeg with libaom-av1.
#
# Later sets: 4:2:2, film grain, YCgCo and the chromaticity-derived matrix (12) from FFmpeg, 4:2:2 with alpha from
# avifenc, superres with two tile groups from aomenc (built as tools/avif/decode_fixtures.sh builds it) muxed by
# FFmpeg; all against avifdec as above. Then the files of tests/cases/std_avif_upright: lossless 4:4:4 (so every
# decoder gives the same RGB) with irot, imir and clap from avifenc, whose expected output is libheif's
# heif-convert, which applies the transforms (tools/avif/upright_golden.py; needs libheif's examples).
set -euo pipefail
cd "$(dirname "$0")/../.."
build=${AVIF_BUILD:-/tmp/libavif-ail}
if [ ! -x "$build/build/avifenc" ]; then
    rm -rf "$build"
    git clone -q --depth 1 --branch v1.1.1 https://github.com/AOMediaCodec/libavif.git "$build"
    cmake -S "$build" -B "$build/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
        -DAVIF_CODEC_DAV1D=LOCAL -DAVIF_CODEC_AOM=LOCAL -DAVIF_LIBYUV=OFF -DAVIF_BUILD_APPS=ON \
        -DAVIF_JPEG=LOCAL -DAVIF_ZLIBPNG=SYSTEM > /dev/null
    ninja -C "$build/build" avifenc avifdec > /dev/null
fi
out=tests/data/avif
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Pillow: synthetic gradients with a disc, some with alpha.
python3 - "$out" "$tmp" <<'PY'
import random, sys
from PIL import Image, ImageDraw
out, tmp = sys.argv[1], sys.argv[2]
random.seed(1)
def pic(w, h, alpha=False):
    im = Image.new("RGBA" if alpha else "RGB", (w, h))
    px = im.load()
    for y in range(h):
        for x in range(w):
            r = (x * 255) // max(1, w - 1)
            g = (y * 255) // max(1, h - 1)
            b = ((x + y) * 7 + random.randint(0, 40)) % 256
            px[x, y] = (r, g, b, (x * 3 + y * 5) % 256) if alpha else (r, g, b)
    d = ImageDraw.Draw(im)
    d.ellipse((w // 4, h // 4, 3 * w // 4, 3 * h // 4), fill=(250, 30, 60, 200) if alpha else (250, 30, 60))
    return im
pic(64, 48).save(f"{out}/rgb420.avif", quality=70)
pic(64, 48).save(f"{out}/rgb444.avif", quality=70, subsampling="4:4:4")
pic(63, 47).save(f"{out}/odd420.avif", quality=70)
pic(64, 48).save(f"{out}/lim420.avif", quality=70, range="limited")
pic(64, 48, True).save(f"{out}/rgba.avif", quality=70)
pic(64, 48, True).save(f"{out}/prem.avif", quality=70, alpha_premultiplied=True)
pic(64, 48).convert("L").save(f"{out}/gray.avif", quality=70)
pic(160, 128, True).save(f"{tmp}/grid.png")
pic(198, 128).save(f"{tmp}/grid_rgb.png")
pic(70, 46).save(f"{tmp}/upright.png")
PY
# FFmpeg: a Mandelbrot set with the colour description of each matrix.
ff() { # name options...
    local name=$1
    shift
    ffmpeg -hide_banner -loglevel error -y -f lavfi -i "mandelbrot=size=96x64:start_scale=1.5" -frames:v 1 \
        -c:v libaom-av1 -still-picture 1 -cpu-used 6 -b:v 0 -crf 30 "$@" -f avif "$out/$name.avif"
}
ff ff10 -pix_fmt yuv420p10le
ff ff12 -pix_fmt yuv420p12le
ff ff709 -pix_fmt yuv420p -colorspace bt709 -color_primaries bt709 -color_trc bt709
ff ff2020 -pix_fmt yuv444p10le -colorspace bt2020nc -color_primaries bt2020 -color_trc smpte2084 -color_range pc
ff ffgbr -pix_fmt gbrp
ff fffcc -pix_fmt yuv420p -colorspace fcc
ff ff240 -pix_fmt yuv420p -colorspace smpte240m
# avifenc: grids (cells of at least 64x64), one with alpha, and 10-bit alpha.
enc="$build/build/avifenc"
"$enc" -q 60 -s 6 --grid 2x2 --ignore-icc "$tmp/grid.png" "$tmp/grid_alpha.avif" > /dev/null
cp "$tmp/grid_alpha.avif" "$out/grid_alpha.avif"
"$enc" -q 60 -s 6 --grid 3x2 -y 420 "$tmp/grid_rgb.png" "$out/grid.avif" > /dev/null
"$enc" -q 60 -s 6 -d 10 -y 444 "$tmp/grid.png" "$out/rgba10.avif" > /dev/null
ff ff422 -pix_fmt yuv422p
ff ff422_10 -pix_fmt yuv422p10le -colorspace bt709 -color_primaries bt709 -color_trc bt709
ff ffgrain -pix_fmt yuv420p -aom-params film-grain-test=1
ff ffgrain10 -pix_fmt yuv444p10le -aom-params film-grain-test=10
ff ffycgco -pix_fmt yuv444p -colorspace ycgco -color_range pc
ff ffycgco420 -pix_fmt yuv420p -colorspace ycgco -color_range pc
ff ffcdnc -pix_fmt yuv420p -colorspace chroma-derived-nc -color_primaries smpte432 -color_trc bt709
ff ffcdnc2020 -pix_fmt yuv444p10le -colorspace chroma-derived-nc -color_primaries bt2020 -color_trc bt709 -color_range pc
"$enc" -q 60 -s 6 -y 422 "$tmp/grid.png" "$out/rgba422.avif" > /dev/null
aom=${AOM_BUILD:-/tmp/aom-ail}
if [ ! -x "$aom/build/aomenc" ]; then
    rm -rf "$aom"
    git clone -q --depth 1 --branch v3.9.1 https://aomedia.googlesource.com/aom "$aom/src"
    cmake -S "$aom/src" -B "$aom/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTS=0 -DENABLE_DOCS=0 \
        -DENABLE_TOOLS=0 > /dev/null
    ninja -C "$aom/build" aomenc > /dev/null
fi
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "mandelbrot=size=128x96:start_scale=1.5" -frames:v 1 -pix_fmt yuv420p \
    "$tmp/sres.y4m"
"$aom/build/aomenc" --limit=1 --obu --cpu-used=6 --end-usage=q --cq-level=30 --superres-mode=1 \
    --superres-kf-denominator=12 --enable-restoration=1 --tile-columns=1 --num-tile-groups=2 -o "$tmp/sres.obu" \
    "$tmp/sres.y4m" 2> /dev/null
ffmpeg -hide_banner -loglevel error -y -i "$tmp/sres.obu" -c:v copy -f avif "$out/sres.avif"
python3 tools/avif/rgba_golden.py "$build/build/avifdec" "$out" > tests/cases/std_avif_decode.out
# irot 1 turns a quarter counterclockwise; imir 0 mirrors top to bottom; --crop writes a clap box.
up() { # name options...
    local name=$1
    shift
    "$enc" -l -s 6 "$@" "$tmp/upright.png" "$out/$name.avif" > /dev/null
}
up rot1 --irot 1
up rot2 --irot 2
up mir0 --imir 0
up mir1 --imir 1
up rot3mir1 --irot 3 --imir 1
up crop --crop 10,6,40,30
up croprot --crop 10,6,40,30 --irot 2 --imir 1
python3 tools/avif/upright_golden.py "$out" > tests/cases/std_avif_upright.out
