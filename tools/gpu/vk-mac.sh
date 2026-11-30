#!/usr/bin/env bash
# Vulkan on the Mac through MoltenVK (std.gpu.22): runs the Vulkan GPU tests and times Vulkan next to Metal.
# MoltenVK has no 64-bit floats, so the decode ops run the soft binary64 (the real-hardware check of that path).
# Run from the repository root of a worktree of the branch to test:  tools/gpu/vk-mac.sh
# Needs Homebrew. Installs molten-vk if missing. Touches only $TMPDIR-style temp dirs and the brew formula.
set -u
cd "$(dirname "$0")/../.."
command -v brew >/dev/null || { echo "vk-mac: Homebrew is needed"; exit 2; }
brew list molten-vk >/dev/null 2>&1 || brew install molten-vk || { echo "vk-mac: brew install molten-vk failed"; exit 2; }
MVK="$(brew --prefix molten-vk)/lib/libMoltenVK.dylib"
[ -f "$MVK" ] || MVK="$(brew --prefix)/lib/libMoltenVK.dylib"
[ -f "$MVK" ] || { echo "vk-mac: libMoltenVK.dylib not found"; exit 2; }
WORK="${TMPDIR:-/tmp}/ail-vk-mac.$$"
mkdir -p "$WORK/lib"
ln -sf "$MVK" "$WORK/lib/libvulkan.so.1"
export AIL_VULKAN_DIR="$WORK/lib"
export DYLD_LIBRARY_PATH="$WORK/lib${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
echo "tip $(git rev-parse HEAD)"
cat > "$WORK/probe.ail" <<'AIL'
use std.gpu

fn main() ! gpu.GpuError
    d := gpu.open_vulkan()?
    print("vulkan device: {d.name()}")
AIL
./ail run "$WORK/probe.ail" 2>&1 | tail -4
./ail run "$WORK/probe.ail" 2>&1 | grep -q "^vulkan device:" || { echo "FAIL: no Vulkan device through MoltenVK (the tests below would skip silently)"; rm -rf "$WORK"; exit 1; }
fail=0
for t in std_gpu_u4i8 std_gpu_quant std_gpu_ops_soft std_gpu_soft; do
  # the tests open the default device (Metal on a Mac); a one-line wrapper opens Vulkan instead
  sed 's/gpu\.open()/gpu.open_vulkan()/' "tests/cases/$t.ail" > "$WORK/$t.ail"
  out="$(./ail run "$WORK/$t.ail" 2>&1)"
  if [ "$out" = "$(cat tests/cases/$t.out)" ]; then echo "PASS $t (Vulkan via MoltenVK)"; else echo "FAIL $t"; echo "$out" | grep -E "error|trap|differs|std\.gpu" | head -8; fail=1; fi
done
echo "--- timing, Metal (default) then Vulkan (MoltenVK)"
./ail run tools/gpu/vkbench.ail 2>&1 | tail -20
rm -rf "$WORK"
exit $fail
