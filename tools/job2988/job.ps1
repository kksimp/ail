# The 2-D convolution on tensor cores (`half`, `split`) on an NVIDIA GPU under Windows (kksimp/ail#2988). Not for merge. From
# the repository root:
#   powershell -ExecutionPolicy Bypass -File tools\job2988\job.ps1
# On CUDA, then on Vulkan: the case and the benchmark with each tile (`AIL_GPU_TILE`). Every step runs even if one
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
    foreach ($tile in '', '64x128x32', '128x64x16') {
        $env:AIL_GPU_TILE = if ($tile) { $tile } else { $null }
        Run-Ail "$api std_gpu_conv2d $tile" 'tests/cases/std_gpu_conv2d.ail' 'tests\cases\std_gpu_conv2d.out'
        Run-Ail "$api conv2dbench $tile" 'tools/gpu/layer/conv2dbench.ail' ''
    }
    $env:AIL_GPU_TILE = $null
    Run-Ail "$api std_gpu_dense" 'tests/cases/std_gpu_dense.ail' 'tests\cases\std_gpu_dense.out'
    Run-Ail "$api conv2dbench again" 'tools/gpu/layer/conv2dbench.ail' ''
}
$env:AIL_GPU, $env:AIL_GPU_TILE = $keep

Write-Host "`n=== SUMMARY $(git rev-parse --short HEAD)"
$script:notes | ForEach-Object { Write-Host $_ }
if ($script:bad.Count -eq 0) { Write-Host 'JOB OK'; exit 0 }
Write-Host 'JOB FAILED'
exit 1
