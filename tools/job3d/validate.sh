#!/bin/bash
# Runs tools/job3d/gpu.ail on Vulkan with the Khronos validation layer and its
# synchronization checks on, and fails on any message of the layer. It finds
# what a software driver forgives and a real card does not: a pass that loads
# what was not stored, a picture read in the wrong layout, a missing barrier.
# From the repository root: tools/job3d/validate.sh
# Uses the machine's Vulkan driver; AIL_VALIDATE_SOFT=1 picks lavapipe.
# Other programs: tools/job3d/validate.sh FILE.ail
set -u
cd "$(dirname "$0")/../.."
layer=""
for d in /usr/share/vulkan/explicit_layer.d /etc/vulkan/explicit_layer.d /usr/local/share/vulkan/explicit_layer.d "${VULKAN_SDK:-/nonexistent}/etc/vulkan/explicit_layer.d" "${VULKAN_SDK:-/nonexistent}/share/vulkan/explicit_layer.d"; do
    [ -f "$d/VkLayer_khronos_validation.json" ] && layer="$d"
done
if [ -z "$layer" ]; then
    if command -v apt-get >/dev/null 2>&1; then
        echo "validate: installing the validation layer (vulkan-validationlayers)"
        (apt-get install -y vulkan-validationlayers || sudo apt-get install -y vulkan-validationlayers) >/dev/null 2>&1
    fi
    [ -f /usr/share/vulkan/explicit_layer.d/VkLayer_khronos_validation.json ] || {
        echo "validate: no Khronos validation layer found (package vulkan-validationlayers, or the Vulkan SDK)"
        exit 2
    }
fi
if [ "${AIL_VALIDATE_SOFT:-0}" = 1 ]; then
    icd=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json 2>/dev/null | head -1)
    [ -n "$icd" ] || { echo "validate: no lavapipe driver found (package mesa-vulkan-drivers)"; exit 2; }
    export VK_ICD_FILENAMES="$icd"
fi
program="${1:-tools/job3d/gpu.ail}"
out=$(mktemp)
VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation \
VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT \
    ./ail run "$program" >"$out" 2>&1
rc=$?
messages=$(grep -c "Validation Error\|Validation Warning\|SYNC-HAZARD" "$out")
if [ "$messages" -gt 0 ]; then
    grep "Validation Error\|Validation Warning\|SYNC-HAZARD" "$out" | sed 's/Object 0: handle[^|]*| //' | cut -c1-400 | sort | uniq -c | sort -rn | head -20
fi
lines=$(grep -c . "$out")
rm -f "$out"
echo "validate: $program exit $rc, $lines lines, $messages messages of the validation layer"
[ "$rc" = 0 ] && [ "$messages" = 0 ]
