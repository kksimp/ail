#!/usr/bin/env bash
# Rewrites tests/data/av1/*.obu: one-frame AV1 streams made by libaom through FFmpeg, one
# per feature the header parser reads, and then the expected output of tests/cases/av1_headers.
# Needs ffmpeg with libaom-av1. The fixtures are small (under 2 KB) and committed; run this only
# to change them.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=tests/data/av1
mkdir -p "$out"
mk() { # name size options...
    local name=$1 size=$2
    shift 2
    ffmpeg -hide_banner -loglevel error -y -f lavfi -i "testsrc2=size=$size" -frames:v 1 \
        -c:v libaom-av1 -cpu-used 8 "$@" -f obu "$out/$name.obu"
}
mk y420 96x80 -pix_fmt yuv420p -still-picture 1 -b:v 0 -crf 20
mk y444 96x80 -pix_fmt yuv444p -still-picture 1 -b:v 0 -crf 45
mk gray 96x80 -pix_fmt gray -still-picture 1 -b:v 0 -crf 30
mk y10 96x80 -pix_fmt yuv420p10le -still-picture 1 -b:v 0 -crf 25
mk full 96x80 -pix_fmt yuv420p -still-picture 0 -b:v 0 -crf 35
mk tiles 320x160 -pix_fmt yuv420p -still-picture 1 -tile-columns 1 -tile-rows 1 -b:v 0 -crf 30
mk lossless 96x80 -pix_fmt yuv420p -still-picture 1 -aom-params lossless=1
mk lr 96x80 -pix_fmt yuv420p -still-picture 1 -b:v 0 -crf 30 -aom-params enable-restoration=1
mk qm 96x80 -pix_fmt yuv420p -still-picture 1 -b:v 0 -crf 30 -aom-params enable-qm=1
python3 tools/avif/headers_golden.py "$out"/{full,gray,lossless,lr,qm,tiles,y10,y420,y444}.obu > tests/cases/av1_headers.out
