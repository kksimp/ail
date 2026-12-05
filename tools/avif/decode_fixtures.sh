#!/usr/bin/env bash
# Rewrites tests/data/av1/dec_*.obu: one-frame AV1 streams made by libaom through FFmpeg. The
# first set has the loop filter, CDEF and loop restoration off, one per decoder path (4:2:0, odd
# size, 4:4:4, monochrome, 10-bit, tiles, lossless, quantiser matrices, 128x128 superblocks with
# delta q and delta lf, segmentation, low and high quantisers); the dec_f* set turns the filters
# on, one at a time and then together across the same paths. Their source is a noisy Mandelbrot
# set, so libaom picks natural-image tools. The dec_p* set is FFmpeg's testsrc2 pattern, for which
# libaom picks palette blocks. The dec_ibc* set
# repeats a 16x16 noise tile, for which libaom picks intra block copy. The dec_422* set is 4:2:2, the dec_grain*
# set has film grain (libaom's test parameter sets), dec_tg splits its tiles over two tile group OBUs and the
# dec_sres* set codes the frame narrower and upscales it (superres; aomenc, as FFmpeg cannot ask for it).
# Then the expected output of tests/cases/av1_decode from FFmpeg's dav1d and libaom decoders
# (tools/avif/decode_golden.py). Needs ffmpeg with libaom-av1 and libdav1d, and git, cmake, ninja, nasm and a C
# compiler for aomenc (libaom v3.9.1, built in $AOM_BUILD, default /tmp/aom-ail, and reused).
set -euo pipefail
cd "$(dirname "$0")/../.."
out=tests/data/av1
mkdir -p "$out"
nf=enable-cdef=0:enable-restoration=0:loopfilter-control=0
mk() { # name size options...
    local name=$1 size=$2
    shift 2
    ffmpeg -hide_banner -loglevel error -y -f lavfi \
        -i "mandelbrot=size=$size:start_scale=1.5,noise=alls=20:allf=t" -frames:v 1 \
        -c:v libaom-av1 -b:v 0 "$@" -f obu "$out/dec_$name.obu"
}
mk y420 96x80 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 30 -aom-params $nf
mk odd 77x45 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 25 -aom-params $nf
mk y444 64x48 -still-picture 1 -cpu-used 6 -pix_fmt yuv444p -crf 35 -aom-params $nf
mk gray 64x48 -still-picture 1 -cpu-used 6 -pix_fmt gray -crf 30 -aom-params $nf
mk y10 64x48 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p10le -crf 30 -aom-params $nf
mk tiles 256x128 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 45 -tile-columns 1 -tile-rows 1 -aom-params $nf
mk lossless 32x32 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -aom-params lossless=1
mk qm 96x64 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 30 -aom-params $nf:enable-qm=1
mk sb128 192x128 -still-picture 1 -cpu-used 4 -pix_fmt yuv420p -crf 40 -aom-params $nf:sb-size=128:deltaq-mode=2:delta-lf-mode=1
mk lowq 64x48 -still-picture 1 -cpu-used 4 -pix_fmt yuv420p -crf 3 -aom-params $nf
mk seg 128x96 -still-picture 0 -cpu-used 4 -pix_fmt yuv420p -crf 40 -aom-params $nf:aq-mode=1
mk highq 128x96 -still-picture 1 -cpu-used 2 -pix_fmt yuv420p -crf 55 -aom-params $nf
r=enable-restoration=1
mk flf 128x96 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 45 -aom-params enable-cdef=0:enable-restoration=0
mk fcdef 128x96 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 45 -aom-params enable-restoration=0:loopfilter-control=0
mk flr 256x192 -still-picture 1 -cpu-used 2 -pix_fmt yuv420p -crf 40 -aom-params $r
mk fodd 157x101 -still-picture 1 -cpu-used 3 -pix_fmt yuv420p -crf 45 -aom-params $r
mk fgray 96x80 -still-picture 1 -cpu-used 3 -pix_fmt gray -crf 40 -aom-params $r
mk fy10 128x96 -still-picture 1 -cpu-used 3 -pix_fmt yuv444p10le -crf 45 -aom-params $r
mk fsb128 192x128 -still-picture 1 -cpu-used 3 -pix_fmt yuv420p -crf 40 -aom-params $r:sb-size=128:deltaq-mode=2:delta-lf-mode=1
# 128x128 superblocks whose last row reaches past the frame (mi_rows % 32 below 16).
mk fsb128e 160x144 -still-picture 1 -cpu-used 3 -pix_fmt yuv420p -crf 40 -aom-params $r:sb-size=128
mk fseg 128x96 -still-picture 0 -cpu-used 3 -pix_fmt yuv420p -crf 40 -aom-params $r:aq-mode=1
mk ftiles 256x128 -still-picture 1 -cpu-used 4 -pix_fmt yuv420p -crf 45 -tile-columns 1 -tile-rows 1 -aom-params $r
mkp() { # name size options...: palette blocks
    local name=$1 size=$2
    shift 2
    ffmpeg -hide_banner -loglevel error -y -f lavfi -i "testsrc2=size=$size" -frames:v 1 \
        -c:v libaom-av1 -b:v 0 "$@" -f obu "$out/dec_$name.obu"
}
mkp pal 128x96 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 30
mkp pal10 96x64 -still-picture 1 -cpu-used 4 -pix_fmt yuv420p10le -crf 30
mkp pal444 96x64 -still-picture 1 -cpu-used 4 -pix_fmt yuv444p -crf 30
mkp palgray 96x64 -still-picture 1 -cpu-used 4 -pix_fmt gray -crf 30
mki() { # name tiles options...: intra block copy (libaom uses it only at cpu-used 1 and below on screen content)
    local name=$1 tiles=$2
    shift 2
    ffmpeg -hide_banner -loglevel error -y -f lavfi \
        -i "color=gray:s=16x16:r=25,noise=alls=60:allf=t,loop=loop=-1:size=1,tile=$tiles,fps=25" -frames:v 1 \
        -c:v libaom-av1 -b:v 0 -still-picture 1 -cpu-used 1 "$@" -f obu "$out/dec_$name.obu"
}
s=tune-content=screen:enable-intrabc=1
mki ibc 8x10 -pix_fmt yuv420p -crf 45 -aom-params $s
mki ibc444 8x10 -pix_fmt yuv444p -crf 45 -aom-params $s
mki ibc10 8x10 -pix_fmt yuv420p10le -crf 45 -aom-params $s
mki ibcgray 8x10 -pix_fmt gray -crf 45 -aom-params $s
mki ibcsb128 12x18 -pix_fmt yuv420p -crf 50 -aom-params $s:sb-size=128
mk 422 96x80 -still-picture 1 -cpu-used 6 -pix_fmt yuv422p -crf 30 -aom-params $r
mk 422nf 96x80 -still-picture 1 -cpu-used 6 -pix_fmt yuv422p -crf 30 -aom-params $nf
mk 42210 128x96 -still-picture 1 -cpu-used 3 -pix_fmt yuv422p10le -crf 40 -aom-params $r
mkp pal422 96x64 -still-picture 1 -cpu-used 4 -pix_fmt yuv422p -crf 30
mk grain 128x96 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 30 -aom-params film-grain-test=1
mk grain10 128x96 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p10le -crf 30 -aom-params film-grain-test=2
mk grain444 96x64 -still-picture 1 -cpu-used 6 -pix_fmt yuv444p -crf 30 -aom-params film-grain-test=3
mk grain422 100x70 -still-picture 1 -cpu-used 6 -pix_fmt yuv422p10le -crf 30 -aom-params film-grain-test=6
mk graingray 100x70 -still-picture 1 -cpu-used 6 -pix_fmt gray -crf 30 -aom-params film-grain-test=9
mk graincfl 100x70 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 30 -aom-params film-grain-test=14
mk graind 128x96 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 30 -aom-params denoise-noise-level=25
mk tg 256x128 -still-picture 1 -cpu-used 6 -pix_fmt yuv420p -crf 40 -tile-columns 1 -tile-rows 1 -aom-params num-tile-groups=2
aom=${AOM_BUILD:-/tmp/aom-ail}
if [ ! -x "$aom/build/aomenc" ]; then
    rm -rf "$aom"
    git clone -q --depth 1 --branch v3.9.1 https://aomedia.googlesource.com/aom "$aom/src"
    cmake -S "$aom/src" -B "$aom/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTS=0 -DENABLE_DOCS=0 \
        -DENABLE_TOOLS=0 > /dev/null
    ninja -C "$aom/build" aomenc > /dev/null
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mks() { # name size pix_fmt aomenc options...: superres on the key frame
    local name=$1 size=$2 pix=$3
    shift 3
    ffmpeg -hide_banner -loglevel error -y -f lavfi -i "mandelbrot=size=$size:start_scale=1.5,noise=alls=20:allf=t" \
        -frames:v 1 -pix_fmt "$pix" -strict -1 "$tmp/src.y4m"
    "$aom/build/aomenc" --limit=1 --obu --end-usage=q --superres-mode=1 "$@" -o "$out/dec_$name.obu" "$tmp/src.y4m" \
        2> /dev/null
}
mks sres 128x96 yuv420p --cpu-used=6 --cq-level=30 --superres-kf-denominator=13
mks sres9 100x70 yuv420p --cpu-used=6 --cq-level=30 --superres-kf-denominator=9 --enable-restoration=1
mks sres422 105x67 yuv422p --profile=2 --cpu-used=5 --cq-level=36 --superres-kf-denominator=11 --enable-restoration=1
mks sres444 96x64 yuv444p10le --profile=1 --input-bit-depth=10 --bit-depth=10 --cpu-used=4 --cq-level=40 \
    --superres-kf-denominator=16 --enable-restoration=1
mks sresgray 128x96 gray --monochrome --cpu-used=6 --cq-level=30 --superres-kf-denominator=12
mks sresall 160x96 yuv420p --cpu-used=4 --cq-level=40 --superres-kf-denominator=14 --enable-restoration=1 \
    --film-grain-test=10 --tile-columns=1 --num-tile-groups=2
python3 tools/avif/decode_golden.py "$out"/dec_*.obu > tests/cases/av1_decode.out
