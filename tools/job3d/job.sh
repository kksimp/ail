#!/usr/bin/env bash
# Checks std.gfx3d (ADR 1692). From the repository root: tools/job3d/job.sh linux | mac
set -uo pipefail
cd "$(dirname "$0")/../.."
step() { echo "== $*"; }
fail=0
run() { step "$*"; "$@" || { echo "FAILED: $*"; fail=1; }; }
step "format (prints what fmt would change)"
./ail fmt std/gfx3d/*.ail tools/job3d/*.ail tests/cases/std_gfx3d_scene.ail std/gfx/host.ail
git diff
git checkout -q -- std tools/job3d tests/cases
step case
./ail run tests/cases/std_gfx3d_scene.ail > /tmp/gfx3d_case.out 2>&1
diff tests/cases/std_gfx3d_scene.out /tmp/gfx3d_case.out && echo case ok || { echo "FAILED: case"; fail=1; }
run ./ail check --no-tests tools/job3d/demo.ail
if [ "${1:-linux}" = linux ]; then
    step "Vulkan"
    if command -v spirv-val >/dev/null 2>&1; then
        ./ail run tools/job3d/spirv.ail /tmp || fail=1
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_vs.spv
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_fs.spv
    else
        echo "no spirv-val (apt install spirv-tools)"
    fi
    run ./ail run tools/job3d/gpu.ail
fi
run ./ail check --no-tests tools/job3d/metal.ail
if [ "${1:-linux}" = mac ]; then
    run ./ail run tools/job3d/metal.ail
    run tools/app-host/macos/run.sh
    step "demo, 12 seconds each route (frame rates)"
    ./ail build tools/job3d/demo.ail -o /tmp/gfx3d_demo || fail=1
    for route in shared copy; do
        echo "route $route"
        AIL_ROOT="$PWD" AIL_3D_PRESENT=$route /tmp/gfx3d_demo > /tmp/gfx3d_demo.out 2>&1 &
        pid=$!
        sleep 6
        screencapture -x "/tmp/gfx3d_demo_$route.png" 2>/dev/null || echo "no screen capture"
        sleep 6
        kill "$pid" 2>/dev/null
        wait "$pid" 2>/dev/null
        cat /tmp/gfx3d_demo.out
    done
fi
[ "$fail" = 0 ] && echo "GFX3D OK" || echo "GFX3D FAILED"
exit "$fail"
