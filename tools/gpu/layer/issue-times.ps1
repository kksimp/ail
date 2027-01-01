# The Windows twin of issue-times.sh (issues 2144, 2494 and 2508), from the repository root:
#   powershell -ExecutionPolicy Bypass -File tools\gpu\layer\issue-times.ps1
# Times CUDA and Vulkan on the same card. Quit other GPU work first. $env:LAYERS = 2 makes a quick trial run.
$ErrorActionPreference = 'Continue'
Set-Location (Resolve-Path (Join-Path $PSScriptRoot '..\..\..'))
$layers = if ($env:LAYERS) { $env:LAYERS } else { '28' }
$log = 'gpu-issue-times.log'
$knobs = 'AIL_GPU', 'AIL_BENCH_SMALL', 'AIL_GPU_PREFILL_TIMING', 'AIL_BENCH_KQ', 'AIL_BENCH_PROMPT'
$was = @{}
foreach ($k in $knobs) { $was[$k] = [Environment]::GetEnvironmentVariable($k) }
function Run([hashtable]$set) {
    foreach ($k in $knobs) { [Environment]::SetEnvironmentVariable($k, $set[$k]) }
    "== " + (($set.Keys | Sort-Object | ForEach-Object { "$_=$($set[$_])" }) -join ' ')
    & .\ail.ps1 run tools/gpu/layer/layer.ail decoder-bench 64 $layers -1 2>&1 | ForEach-Object { "$_" }
    if ($LASTEXITCODE -ne 0) { "FAILED" }
}
& {
    git log --oneline -1
    foreach ($h in 'cuda', 'vulkan') {
        Run @{ AIL_GPU = $h; AIL_BENCH_SMALL = '1'; AIL_GPU_PREFILL_TIMING = '1' }
        Run @{ AIL_GPU = $h; AIL_BENCH_KQ = '0' }
        Run @{ AIL_GPU = $h; AIL_BENCH_KQ = '1' }
        Run @{ AIL_GPU = $h; AIL_BENCH_KQ = '0'; AIL_BENCH_PROMPT = '1024' }
        Run @{ AIL_GPU = $h; AIL_BENCH_KQ = '0'; AIL_BENCH_PROMPT = '2048' }
    }
} | Tee-Object -FilePath $log
foreach ($k in $knobs) { [Environment]::SetEnvironmentVariable($k, $was[$k]) }
"Saved to $log"
