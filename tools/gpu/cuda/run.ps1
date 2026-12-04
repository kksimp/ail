# The `--accel` offload on CUDA on Windows (ADR 1494, std.gpu.58 with std.gpu.60): the PowerShell twin of run.sh.
# Every offload and `gpu.Vec` test case is built with `--accel` (`--accel=marked` for the marked one), run on this
# machine's NVIDIA device with `AIL_GPU=cuda` (`nvcuda.dll`, installed with the display driver), and must print its
# golden and run at least one kernel on the GPU.
#   tools\gpu\cuda\run.ps1      from the repository root
$ErrorActionPreference = 'Continue'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
Set-Location $root
$ail = Join-Path $root 'ail.ps1'
$work = Join-Path $env:TEMP "ail-cu-$PID"
New-Item -ItemType Directory -Force -Path $work | Out-Null
$fail = $false
$tests = 'gpu_offload_fallback', 'gpu_offload_int', 'gpu_offload_kept_stale', 'gpu_offload_mapped', 'gpu_offload_marked',
    'gpu_vec_free', 'gpu_vec_read', 'gpu_vec_small'
foreach ($t in $tests) {
    $env:AIL_ACCEL = if ($t -eq 'gpu_offload_marked') { 'marked' } else { '1' }
    $exe = Join-Path $work "$t.exe"
    & powershell -NoProfile -ExecutionPolicy Bypass -File $ail build "tests/cases/$t.ail" -o ($exe -replace '\\', '/') *> (Join-Path $work "$t.build")
    Remove-Item Env:AIL_ACCEL
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $exe)) { "FAIL ${t}: does not build"; $fail = $true; continue }
    $env:AIL_PAR_LOG = '1'
    $env:AIL_GPU = 'cuda'
    # The program's `gpu:` lines go to stderr; Windows PowerShell would report each as an error record.
    $ErrorActionPreference = 'SilentlyContinue'
    & $exe > (Join-Path $work "$t.out") 2> (Join-Path $work "$t.err")
    $ErrorActionPreference = 'Continue'
    Remove-Item Env:AIL_PAR_LOG
    Remove-Item Env:AIL_GPU
    $got = (Get-Content (Join-Path $work "$t.out") -Raw) -replace "`r", ''
    $want = (Get-Content "tests/cases/$t.out" -Raw) -replace "`r", ''
    $gpu = @(Select-String -Path (Join-Path $work "$t.err") -Pattern 'the GPU').Count
    if ($got -ne $want) { "FAIL ${t}: output differs"; $fail = $true }
    elseif ($gpu -eq 0) { "FAIL ${t}: no kernel ran on the GPU"; Get-Content (Join-Path $work "$t.err") | Select-Object -First 5; $fail = $true }
    else { "ok   $t ($gpu on the GPU)" }
}
if ($fail) { 'CUDA OFFLOAD RED'; exit 1 }
'CUDA OFFLOAD GREEN'
