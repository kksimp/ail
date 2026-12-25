#!/usr/bin/env bash
# Checks std.gfx3d (ADR 1692). From the repository root: tools/job3d/job.sh linux | mac
set -uo pipefail
cd "$(dirname "$0")/../.."
step() { echo "== $*"; }
fail=0
run() { step "$*"; "$@" || { echo "FAILED: $*"; fail=1; }; }
# Runs the demo in a window by each route: its frame rate, how many frames went
# which way, and a picture of the window. `capture FILE` takes the picture.
# `post` is the shared route with ambient occlusion and bloom on (std.gfx3d.45, .46).
# `lost` (Mac only) is the shared route whose host loses the 90th frame's surface: the
# program copies from then on, and the window must go on moving.
routes="shared copy post"
demo() {
    step "demo, 12 seconds each route (frame rates and the window's pixels)"
    ./ail build tools/job3d/demo.ail -o /tmp/gfx3d_demo || fail=1
    for route in $routes; do
        echo "route $route"
        rm -f "/tmp/gfx3d_host_$route.log" "/tmp/gfx3d_demo_$route.png"
        present=$route; post=0; lose=0
        [ "$route" = post ] && { present=shared; post=1; }
        [ "$route" = lost ] && { present=shared; lose=90; }
        AIL_ROOT="$PWD" AIL_3D_PRESENT=$present AIL_DEMO_POST=$post AIL_3D_TEST_LOSE=$lose AIL_3D_TRACE="/tmp/gfx3d_host_$route.log" \
            /tmp/gfx3d_demo > /tmp/gfx3d_demo.out 2>&1 &
        pid=$!
        sleep 6
        if capture "/tmp/gfx3d_demo_$route.png"; then
            run ./ail run tools/job3d/shot.ail "/tmp/gfx3d_demo_$route.png"
        else
            echo "FAILED: cannot capture the window (route $route)"
            fail=1
        fi
        if [ "$route" = lost ]; then
            sleep 2
            if capture /tmp/gfx3d_demo_lost2.png && ! cmp -s /tmp/gfx3d_demo_lost.png /tmp/gfx3d_demo_lost2.png; then
                echo "the copied frames go on moving"
            else
                echo "FAILED: the window stood still after a lost surface"
                fail=1
            fi
        fi
        sleep 6
        kill "$pid" 2>/dev/null
        wait "$pid" 2>/dev/null
        cat /tmp/gfx3d_demo.out
        cat "/tmp/gfx3d_host_$route.log" 2>/dev/null | head -12
        grep -q "frames a second" /tmp/gfx3d_demo.out || { echo "FAILED: no frame rate (route $route)"; fail=1; }
        counts=$(grep "frames shared," /tmp/gfx3d_demo.out | tail -1)
        case "$route" in
            shared|post) echo "$counts" | grep -Eq "^[1-9][0-9]* frames shared, 0 copied$" || { echo "FAILED: the shared route copied frames: $counts"; fail=1; } ;;
            copy) echo "$counts" | grep -Eq "^0 frames shared, [1-9][0-9]* copied$" || { echo "FAILED: the copy route did not copy: $counts"; fail=1; } ;;
            lost) echo "$counts" | grep -Eq "^[1-9][0-9]* frames shared, [1-9][0-9]* copied$" || { echo "FAILED: a lost surface did not turn to copying: $counts"; fail=1; } ;;
        esac
    done
}
step "format (prints what fmt would change)"
# Formats copies, so that no run touches the tree.
copies=$(mktemp -d)
for f in std/gfx3d/*.ail tools/job3d/*.ail tests/cases/std_gfx3d_scene.ail std/gfx/host.ail; do
    mkdir -p "$copies/$(dirname "$f")"
    cp "$f" "$copies/$f"
    ./ail fmt "$copies/$f" >/dev/null
    diff -u --label "$f" --label "$f (formatted)" "$f" "$copies/$f"
done
rm -rf "$copies"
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
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_svs.spv
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_sfs.spv
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_lvs.spv
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_lfs.spv
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_cfs.spv
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_ovs.spv
        run spirv-val --target-env vulkan1.1 /tmp/gfx3d_ofs.spv
    else
        echo "no spirv-val (apt install spirv-tools)"
    fi
fi
# The GPU's pictures against the CPU's: Vulkan on Linux, Metal on a Mac.
# A line that ends in `false` is a check that failed, whatever the program returns.
step "./ail run tools/job3d/gpu.ail"
./ail run tools/job3d/gpu.ail 2>&1 | tee /tmp/gfx3d_gpu.txt
[ "${PIPESTATUS[0]}" = 0 ] || { echo "FAILED: ./ail run tools/job3d/gpu.ail"; fail=1; }
wrong=$(grep -c 'false$' /tmp/gfx3d_gpu.txt)
[ "$wrong" = 0 ] || { echo "FAILED: gpu.ail has $wrong lines that end in false"; fail=1; }
# A large world: what a frame costs, and a frame that hands over a mesh or a picture.
run ./ail run tools/job3d/world.ail
run ./ail check --no-tests tools/job3d/metal.ail
if [ "${1:-linux}" = mac ]; then
    run ./ail run tools/job3d/metal.ail
    run tools/app-host/macos/run.sh
    step "surfaces between two processes (prints every return code)"
    run ./ail build tools/job3d/send.ail -o /tmp/gfx3d_send
    run swiftc -O tools/job3d/port.swift -framework IOSurface -o /tmp/gfx3d_port
    run /tmp/gfx3d_port /tmp/gfx3d_send
fi
if [ "${1:-linux}" = mac ]; then
    capture() {
        win=$(swift tools/job3d/winid.swift AILAppHost 2>/dev/null)
        [ -n "$win" ] && screencapture -x -o -l"$win" "$1"
    }
    routes="shared copy post lost"
    demo
    # The overlay in step with its frame (std.gfx3d.54): without the frame given
    # to the GPU ahead, a picture of the window holds one frame.
    step "overlay in step with the frame"
    ./ail build tools/job3d/overlay.ail -o /tmp/gfx3d_overlay || fail=1
    AIL_ROOT="$PWD" AIL_3D_PRESENT=shared AIL_OVERLAY_FIRST=1 /tmp/gfx3d_overlay >/dev/null 2>&1 &
    shown=$!
    sleep 5
    capture /tmp/gfx3d_overlay.png
    kill "$shown" 2>/dev/null
    wait "$shown" 2>/dev/null
    said=$(/tmp/gfx3d_overlay /tmp/gfx3d_overlay.png)
    echo "$said"
    [ "$said" = "overlay: the square is 0 away from its frame's grey, a frame showed true" ] || { echo "FAILED: overlay (shared route)"; fail=1; }
elif command -v Xvfb >/dev/null 2>&1 && command -v import >/dev/null 2>&1; then
    run tools/app-host/linux/run.sh
    Xvfb :97 -screen 0 1400x900x24 >/dev/null 2>&1 &
    screen=$!
    export DISPLAY=:97
    sleep 2
    capture() { import -window root "$1"; }
    demo
    # The overlay in step with its frame (std.gfx3d.54): 0 away with the option, on both routes.
    step "overlay in step with the frame"
    ./ail build tools/job3d/overlay.ail -o /tmp/gfx3d_overlay || fail=1
    for route in shared copy; do
        AIL_ROOT="$PWD" AIL_3D_PRESENT=$route AIL_OVERLAY_FIRST=1 timeout 8 /tmp/gfx3d_overlay >/dev/null 2>&1 &
        shown=$!
        sleep 5
        capture /tmp/gfx3d_overlay.png
        # Only the program: a bare `wait` also waits for the display, which never ends.
        wait "$shown"
        said=$(/tmp/gfx3d_overlay /tmp/gfx3d_overlay.png)
        echo "route $route: $said"
        [ "$said" = "overlay: the square is 0 away from its frame's grey, a frame showed true" ] || { echo "FAILED: overlay (route $route)"; fail=1; }
    done
    step "layout changes around the view (std.gfx3d.10)"
    ./ail build tools/job3d/rebuild.ail -o /tmp/gfx3d_rebuild || fail=1
    AIL_ROOT="$PWD" AIL_3D_PRESENT=shared /tmp/gfx3d_rebuild > /tmp/gfx3d_rebuild.out 2>&1 &
    pid=$!
    sleep 20
    kill "$pid" 2>/dev/null
    wait "$pid" 2>/dev/null
    grep '^rebuild step' /tmp/gfx3d_rebuild.out | tail -1
    grep -Eq '^rebuild step 120: [1-9][0-9]* shared, 0 copied$' /tmp/gfx3d_rebuild.out || { echo "FAILED: the view did not stay through layout changes"; fail=1; }
    kill "$screen"
else
    echo "no window test (apt install xvfb imagemagick libgtk-3-dev)"
fi
[ "$fail" = 0 ] && echo "GFX3D OK" || echo "GFX3D FAILED"
exit "$fail"
