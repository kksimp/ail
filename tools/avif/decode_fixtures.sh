#!/usr/bin/env bash
# Rewrites tests/data/av1/dec_*.obu: one-frame AV1 streams made by libaom through FFmpeg with the
# loop filter, CDEF and loop restoration off, one per decoder path (4:2:0, odd size, 4:4:4,
# monochrome, 10-bit, tiles, lossless, quantiser matrices, 128x128 superblocks with delta q and delta lf, segmentation, low
# and high quantisers), then the expected output of tests/cases/av1_decode from FFmpeg's dav1d and
# libaom decoders (tools/avif/decode_golden.py). The source is a noisy Mandelbrot set, so libaom
# picks natural-image tools (no palette). Needs ffmpeg with libaom-av1 and libdav1d.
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
python3 tools/avif/decode_golden.py "$out"/dec_*.obu > tests/cases/av1_decode.out
