# The plain f32 tiles of std.gpu.dense and the 2-D convolution on an NVIDIA GPU under Windows (kksimp/ail#2988). Not for merge. From
# the repository root:
#   powershell -ExecutionPolicy Bypass -File tools\job2988\job.ps1
# On CUDA, then on Vulkan: two cases, then two benchmarks with each tile (`AIL_GPU_TILE`). Every step runs even if one
# before it fails. The last line is JOB OK or JOB FAILED.
$ErrorActionPreference = 'Continue'
Set-Location (Join-Path $PSScriptRoot '..\..')
$script:bad = @()
$script:notes = @()

# Each program is its own process under cmd, which merges its two streams: PowerShell 5.1 turns a redirected line on stderr into
# an error, and ail.ps1 stops at those.
function Run-Ail([string]$name, [string]$file, [string]$golden) {
    Write-Host "=== $name"
    $t = Get-Date
    $text = (cmd /c "powershell -NoProfile -ExecutionPolicy Bypass -File .\ail.ps1 run $file 2>&1" | ForEach-Object { "$_" }) -join "`n"
    $rc = $LASTEXITCODE
    $secs = [int]((Get-Date) - $t).TotalSeconds
    Write-Host $text
    $ok = ($rc -eq 0)
    if ($ok -and $golden) {
        $want = ((Get-Content $golden -Raw) -replace "`r", '').Trim()
        # the first run may also print that it built the compiler, so the golden's text has to end the output
        $ok = ($text -replace "`r", '').Trim().EndsWith($want)
    }
    $word = if ($ok) { 'ok  ' } else { 'FAIL' }
    $script:notes += "$word $name (exit $rc, $secs s)"
    if (-not $ok) { $script:bad += $name }
}

$keep = $env:AIL_GPU, $env:AIL_GPU_TILE
nvidia-smi --query-gpu=name,driver_version,utilization.gpu,memory.used --format=csv
foreach ($api in 'cuda', 'vulkan') {
    $env:AIL_GPU = $api
    $env:AIL_GPU_TILE = $null
    Run-Ail "$api probe" 'tools/job2988/probe.ail' ''
    foreach ($c in 'std_gpu_dense', 'std_gpu_conv2d') {
        foreach ($tile in '', '64x64') {
            $env:AIL_GPU_TILE = if ($tile) { $tile } else { $null }
            Run-Ail "$api $c $tile" "tests/cases/$c.ail" "tests\cases\$c.out"
        }
    }
    foreach ($tile in '', 'simd', '128x128', '128x64', '64x128', '64x64', '32x64', '32x32', '16x32') {
        $env:AIL_GPU_TILE = if ($tile) { $tile } else { $null }
        Run-Ail "$api densebench $tile" "tools/gpu/layer/densebench.ail" ''
    }
    foreach ($tile in '', 'simd', '128x128', '128x64', '64x128', '64x64', '128x32', '256x32', '64x32') {
        $env:AIL_GPU_TILE = if ($tile) { $tile } else { $null }
        Run-Ail "$api conv2dbench $tile" "tools/gpu/layer/conv2dbench.ail" ''
    }
}
$env:AIL_GPU, $env:AIL_GPU_TILE = $keep

Write-Host "`n=== SUMMARY $(git rev-parse --short HEAD)"
$script:notes | ForEach-Object { Write-Host $_ }
if ($script:bad.Count -eq 0) { Write-Host 'JOB OK'; exit 0 }
Write-Host 'JOB FAILED'
exit 1
