#!/usr/bin/env bash
# The `--accel` offload on Vulkan (ADR 1496, std.gpu.60): every offload and `gpu.Vec` test case built with
# `--accel` (`--accel=marked` for the marked one), run on this host's Vulkan device, must print its golden and
# run at least one kernel on the GPU. With `spirv-val` installed, each kernel's SPIR-V module is validated; with the
# Khronos validation layer installed, the runs go through it (core, synchronization and the AMD best-practice
# checks) and any VUID or SYNC message fails the run. Linux; `run.ps1` is the same on Windows.
# Usage, from the repository root: tools/gpu/vulkan/run.sh
set -u
root="$(cd "$(dirname "$0")/../../.." && pwd)"
cd "$root"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
layer=0
for d in /usr/share/vulkan/explicit_layer.d /usr/local/share/vulkan/explicit_layer.d /etc/vulkan/explicit_layer.d; do
    [ -f "$d/VkLayer_khronos_validation.json" ] && layer=1
done
cat > "$work/vk_layer_settings.txt" <<SETTINGS
khronos_validation.debug_action = VK_DBG_LAYER_ACTION_LOG_MSG
khronos_validation.report_flags = error,warn
khronos_validation.log_filename = $work/vk.log
khronos_validation.enables = VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT,VK_VALIDATION_FEATURE_ENABLE_BEST_PRACTICES_EXT,VALIDATION_CHECK_ENABLE_VENDOR_SPECIFIC_AMD
SETTINGS
fail=0
for t in gpu_offload_fallback gpu_offload_int gpu_offload_kept_stale gpu_offload_mapped gpu_offload_marked \
    gpu_list_kept gpu_vec_free gpu_vec_put gpu_vec_read gpu_vec_small; do
    mode=1
    [ "$t" = gpu_offload_marked ] && mode=marked
    if ! AIL_ACCEL=$mode ./ail build "tests/cases/$t.ail" -o "$work/$t" > "$work/$t.build" 2>&1; then
        echo "FAIL $t: does not build"; cat "$work/$t.build"; fail=1; continue
    fi
    if command -v spirv-val > /dev/null && command -v python3 > /dev/null; then
        python3 -I - "$work/$t" <<'PY' || fail=1
import re, struct, subprocess, sys
data = open(sys.argv[1], 'rb').read()
bad = 0
for i, m in enumerate(re.finditer(rb'// spirv:([0-9a-f]+)', data)):
    h = m.group(1).decode()
    words = [int(h[k:k + 8], 16) for k in range(0, len(h), 8)]
    path = f'{sys.argv[1]}.{i}.spv'
    open(path, 'wb').write(struct.pack('<%dI' % len(words), *words))
    r = subprocess.run(['spirv-val', '--target-env', 'vulkan1.1', path], capture_output=True, text=True)
    if r.returncode != 0:
        print(f'FAIL {sys.argv[1]}: kernel {i} is not valid SPIR-V\n{r.stdout}{r.stderr}')
        bad = 1
for m in re.finditer(rb'// spirv-none: ([^\x00\n]*)', data):
    print(f'note {sys.argv[1]}: a kernel has no SPIR-V: {m.group(1).decode()}')
sys.exit(bad)
PY
    fi
    rm -f "$work/vk.log"
    if [ "$layer" = 1 ]; then
        VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation VK_LAYER_SETTINGS_PATH="$work/vk_layer_settings.txt" \
            AIL_GPU=vulkan AIL_PAR_LOG=1 "$work/$t" > "$work/$t.out" 2> "$work/$t.err"
    else
        AIL_GPU=vulkan AIL_PAR_LOG=1 "$work/$t" > "$work/$t.out" 2> "$work/$t.err"
    fi
    if ! diff -q "$work/$t.out" "tests/cases/$t.out" > /dev/null; then
        echo "FAIL $t: output differs"; diff "$work/$t.out" "tests/cases/$t.out" | head -20; fail=1
    elif ! grep -q "the GPU" "$work/$t.err"; then
        echo "FAIL $t: no kernel ran on the GPU"; grep "^gpu:" "$work/$t.err" | head -5; fail=1
    elif [ -f "$work/vk.log" ] && grep -q "VUID\|SYNC-" "$work/vk.log"; then
        echo "FAIL $t: the validation layer reported"; grep -o "\(VUID\|SYNC\)-[A-Za-z0-9_-]*" "$work/vk.log" | sort | uniq -c; fail=1
    else
        echo "ok   $t ($(grep -c 'the GPU' "$work/$t.err") on the GPU)"
    fi
done
[ "$layer" = 1 ] || echo "note: no Khronos validation layer; the runs were not validated"
command -v spirv-val > /dev/null || echo "note: no spirv-val; the modules were not validated"
if [ "$fail" = 0 ]; then echo "VULKAN OFFLOAD GREEN"; else echo "VULKAN OFFLOAD RED"; exit 1; fi
