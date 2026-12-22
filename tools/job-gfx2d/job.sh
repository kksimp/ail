#!/bin/sh
# Builds this branch and runs the std.gfx checks and the 5,000-shape timing. From the repo root:
#   sh tools/job-gfx2d/job.sh
set -u
cd "$(dirname "$0")/../.."
fail=0
for t in std_gfx_shapes std_gfx_state std_gfx_order std_gfx_script std_gfx_text std_gfx_pixels std_gfx_attach std_gfx_pad; do
    if ./ail run "tests/cases/$t.ail" 2>/dev/null | diff "tests/cases/$t.out" -; then echo "ok $t"; else echo "FAIL $t"; fail=1; fi
done
./ail check tools/gfxbench/shapes.ail || fail=1
./ail run tools/gfxbench/shapes.ail || fail=1
./ail fmt --check std/gfx/gfx.ail std/gfx/host.ail tests/cases/std_gfx_shapes.ail tests/cases/std_gfx_state.ail tests/cases/std_gfx_order.ail tools/gfxbench/shapes.ail || {
    echo "--- fmt diff"; ./ail fmt std/gfx/gfx.ail std/gfx/host.ail tests/cases/std_gfx_shapes.ail tests/cases/std_gfx_state.ail tests/cases/std_gfx_order.ail tools/gfxbench/shapes.ail; git diff; fail=1; }
echo "gfx2d job: $([ $fail = 0 ] && echo GREEN || echo RED)"
exit $fail
