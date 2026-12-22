# kksimp/ail#2881, #2872 (PR #2948): std.gpu on the RTX 3070 on Windows, before and after ADR 1661. Pushes nothing.
#   powershell -NoProfile -ExecutionPolicy Bypass -File jobs\job-cuda.ps1 -Repo C:\path\to\ail -Out E:\cuda-2881 -Sha SHA
# Uses its own worktree of SHA in Out. Everything it prints also goes to Out\report.txt; the last line is the verdict.
param([Parameter(Mandatory = $true)][string]$Repo, [string]$Out = 'E:\cuda-2881', [Parameter(Mandatory = $true)][string]$Sha)
$ErrorActionPreference = 'Continue'
$start = Get-Date
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$report = Join-Path $Out 'report.txt'
Set-Content -Path $report -Value ''
function Say([string]$s) { Write-Output $s; Add-Content -Path $report -Value $s }
$switches = 'AIL_CUDA_BLOCK', 'AIL_CUDA_STAGE', 'AIL_CUDA_GRAPH', 'AIL_GPU_REPLAY_SLOTS', 'AIL_GPU_CU_TIMING'
# Run a program with the switches of `$set`: its status, or -999 after `$secs` seconds. Its output is in run.out and run.err.
function Run([string]$exe, [string[]]$with, [hashtable]$set, [int]$secs) {
    foreach ($k in $switches) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
    foreach ($k in $set.Keys) { Set-Item "Env:$k" ([string]$set[$k]) }
    $o = @{ FilePath = $exe; PassThru = $true; NoNewWindow = $true; WorkingDirectory = $w
        RedirectStandardOutput = (Join-Path $Out 'run.out'); RedirectStandardError = (Join-Path $Out 'run.err') }
    if ($with.Count -gt 0) { $o.ArgumentList = $with }
    $p = Start-Process @o
    $null = $p.Handle
    $code = -999
    if ($p.WaitForExit($secs * 1000)) { $p.WaitForExit(); $code = $p.ExitCode } else { Stop-Process -Id $p.Id -Force; Start-Sleep 1 }
    foreach ($k in $switches) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
    $script:code = $code
}
function Text([string]$f) { $t = Get-Content -LiteralPath $f -Raw; if ($null -eq $t) { '' } else { ([string]$t) -replace "`r", '' } }
function Head([string]$s, [int]$n) { if ($s.Length -gt $n) { $s.Substring(0, $n) } else { $s } }
function Build([string]$src, [string]$exe) {
    $log = Join-Path $Out 'build.log'
    Remove-Item -LiteralPath $exe -ErrorAction SilentlyContinue
    & cmd /c "powershell -NoProfile -ExecutionPolicy Bypass -File `"$ail`" build $src -o `"$($exe -replace '\\', '/')`" > `"$log`" 2>&1"
    Test-Path -LiteralPath $exe
}
function Show([string]$title, [string]$exe, [hashtable]$set) {
    Run $exe @() $set 600
    Say "-- $title$(if ($code -ne 0) { " (EXIT $code)" })"
    Say ((Text (Join-Path $Out 'run.out')).TrimEnd())
    if ($code -ne 0) { $script:bad += "$title exited $code"; Say (Head (Text (Join-Path $Out 'run.err')) 1500) }
    if ((Text (Join-Path $Out 'run.out')) -match 'DIFFER') { $script:bad += "${title}: sums differ" }
}
function Lines([string]$title, [string]$exe, [hashtable]$set, [string]$pattern, [int]$last) {
    Run $exe @() $set 600
    Say "-- $title"
    Get-Content (Join-Path $Out 'run.err'), (Join-Path $Out 'run.out') | Where-Object { $_ -match $pattern } | Select-Object -Last $last | ForEach-Object { Say $_ }
}
$bad = @()
$code = 0
Set-Location $Repo
& git fetch -q origin
$w = Join-Path $Out 'w'
if (-not (Test-Path $w)) { & git worktree add -q --detach $w $Sha }
Set-Location $w
& git checkout -q --detach $Sha
$head = [string](& git rev-parse HEAD)
if ($head -ne $Sha) { Say "STOPPED: the worktree is at $head, not $Sha"; exit 2 }
Say "head $head, $(Get-Date -Format s)"
Say ([string](& nvidia-smi --query-gpu=name,driver_version,memory.used,utilization.gpu --format=csv,noheader))
$ail = Join-Path $w 'ail.ps1'
$env:AIL_GPU = 'cuda'
$env:AIL_CACHE_DIR = (Join-Path $Out 'cache') -replace '\\', '/'

$dispatch = Join-Path $Out 'dispatch.exe'
$moe = Join-Path $Out 'moe.exe'
if (-not (Build 'tools/gpu/cuda/dispatch.ail' $dispatch)) { Say 'STOPPED: dispatch.ail does not build'; Say (Head (Text (Join-Path $Out 'build.log')) 4000); exit 2 }
if (-not (Build 'tools/gpu/cuda/moebench.ail' $moe)) { Say 'STOPPED: moebench.ail does not build'; Say (Head (Text (Join-Path $Out 'build.log')) 4000); exit 2 }
Run $dispatch @() @{} 300
if ((Text (Join-Path $Out 'run.out')) -notmatch 'cuda true') {
    Say "STOPPED: no CUDA device from this session (exit $code)"
    Say (Text (Join-Path $Out 'run.out')); Say (Head (Text (Join-Path $Out 'run.err')) 1500)
    exit 2
}
$old = @{ AIL_CUDA_BLOCK = 0; AIL_CUDA_STAGE = 0; AIL_GPU_REPLAY_SLOTS = 1 }

Say '== the std.gpu cases on CUDA'
$okCount = 0
foreach ($f in Get-ChildItem 'tests/cases/std_gpu_*.ail') {
    $b = $f.BaseName
    $exe = Join-Path $Out 'case.exe'
    if (-not (Build "tests/cases/$b.ail" $exe)) { Say "FAIL ${b}: does not build"; Say (Head (Text (Join-Path $Out 'build.log')) 800); $bad += "$b does not build"; continue }
    $want = Text "tests/cases/$b.out"
    Run $exe @() @{} 600
    $got = Text (Join-Path $Out 'run.out')
    if ($code -eq 0 -and $got -eq $want) { $okCount++; continue }
    Say "FAIL $b (exit $code)"; Say (Head (Text (Join-Path $Out 'run.err')) 1200); Say (Head $got 600)
    # Is it this change, the machine, or older than this change?
    Run $exe @() @{} 600; $again = ($code -eq 0 -and (Text (Join-Path $Out 'run.out')) -eq $want)
    Run $exe @() $old 600; $before = ($code -eq 0 -and (Text (Join-Path $Out 'run.out')) -eq $want)
    Say "   again: $(if ($again) { 'ok' } else { 'fails' }); with the old paths: $(if ($before) { 'ok' } else { 'fails' })"
    $bad += "$b (again: $again, old paths: $before)"
}
Say "$okCount cases ok"

Say '== a mixture-of-experts step (#2881)'
foreach ($r in 1..3) {
    Show "round $r, old paths" $moe $old
    Show "round $r, staging only" $moe @{ AIL_CUDA_BLOCK = 0 }
    Show "round $r, blocks and staging, one graph" $moe @{ AIL_GPU_REPLAY_SLOTS = 1 }
    Show "round $r, all" $moe @{}
}
Lines 'old paths, launch and device time of a run' $moe @{ AIL_CUDA_BLOCK = 0; AIL_CUDA_STAGE = 0; AIL_GPU_CU_TIMING = 1 } 'cuda run' 6
Lines 'all, launch and device time of a run' $moe @{ AIL_GPU_CU_TIMING = 3 } 'cuda replay' 8

Say '== one more dispatch (#2872)'
foreach ($r in 1..3) {
    Show "round $r, before" $dispatch $old
    Show "round $r, after" $dispatch @{}
}
Show 'after, job by job' $dispatch @{ AIL_CUDA_GRAPH = 0 }
Run $dispatch @() @{ AIL_GPU_CU_TIMING = 3 } 600
Say '-- after, where the time of a replayed run goes (every 25th run)'
$k = 0
Get-Content (Join-Path $Out 'run.err'), (Join-Path $Out 'run.out') | Where-Object { $_ -match 'cuda replay' } | ForEach-Object { $k++; if ($k % 25 -eq 10) { Say $_ } }

$whea = @(Get-WinEvent -FilterHashtable @{ LogName = 'System'; ProviderName = 'Microsoft-Windows-WHEA-Logger'; StartTime = $start } -ErrorAction SilentlyContinue)
Say "hardware errors logged while it ran: $($whea.Count)"
Say "minutes: $([int]((Get-Date) - $start).TotalMinutes)"
if ($bad.Count -eq 0) { Say 'CUDA JOB GREEN'; exit 0 }
Say "CUDA JOB RED ($($bad.Count))"; $bad | ForEach-Object { Say "  $_" }
exit 1
