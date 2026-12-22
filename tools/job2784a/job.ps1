# The attention of a speech encoder's layer on an NVIDIA GPU under Windows (kksimp/ail#2784). Not for merge. From the
# repository root:
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\job2784a\job.ps1
# Three runs of one benchmark: CUDA, CUDA without tensor cores, Vulkan. The last line is JOB OK or JOB FAILED.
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

$keep = $env:AIL_GPU, $env:AIL_GPU_CUDA_MMA
nvidia-smi --query-gpu=name,driver_version,utilization.gpu,memory.used --format=csv
foreach ($run in @('cuda', ''), @('cuda', '0'), @('vulkan', '')) {
    $env:AIL_GPU = $run[0]
    $env:AIL_GPU_CUDA_MMA = if ($run[1]) { $run[1] } else { $null }
    Run-Ail "$($run[0]) attnbench mma=$($run[1])" 'tools/gpu/layer/attnbench.ail' ''
}
$env:AIL_GPU, $env:AIL_GPU_CUDA_MMA = $keep

Write-Host "`n=== SUMMARY $(git rev-parse --short HEAD)"
$script:notes | ForEach-Object { Write-Host $_ }
if ($script:bad.Count -eq 0) { Write-Host 'JOB OK'; exit 0 }
Write-Host 'JOB FAILED'
exit 1
