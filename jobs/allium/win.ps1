# Windows parking hang (std_attach_listen with AIL_PARK=1): main against the fix, on Eva's PC. From a kksimp/ail clone:
#   git fetch origin; git show origin/claude/project-thread-lz39tx-jobs:jobs/allium/win.ps1 > $env:TEMP\allium.ps1; powershell -ExecutionPolicy Bypass -File $env:TEMP\allium.ps1
param([int]$Runs = 30, [int]$Limit = 60)
$M = 'e2f012db6fb72efb8f328c5539a8079931e384f7'
$C = '86d1dda728fcc72950b34a99b95318e77c9f8e47'
$ErrorActionPreference = 'Continue'
$W = Join-Path (Split-Path -Parent (git rev-parse --show-toplevel)) 'allium-asks'
New-Item -ItemType Directory -Force -Path $W | Out-Null
git fetch -q origin main claude/project-thread-lz39tx-all
$env:AIL_APP_HOST = 'C:/nonexistent/ail-app-host'

# Runs EXE N times with a time limit. Only the processes this script starts (and their children) are ended.
function Repeat-Run([string]$name, [string]$exe, [string]$want, [int]$n) {
    $good = 0; $hung = 0; $diff = 0
    $text = ([IO.File]::ReadAllText($want)) -replace "`r", ''
    for ($i = 1; $i -le $n; $i++) {
        $o = "$W\got.txt"; $e = "$W\err.txt"
        $p = Start-Process -FilePath $exe -NoNewWindow -PassThru -RedirectStandardOutput $o -RedirectStandardError $e
        $null = $p.Handle
        if (-not $p.WaitForExit($Limit * 1000)) { $hung++; & taskkill /T /F /PID $p.Id 2>&1 | Out-Null; Start-Sleep 1; if ($hung -ge 3) { break }; continue }
        $p.WaitForExit()
        $got = ([IO.File]::ReadAllText($o)) -replace "`r", ''
        if ($p.ExitCode -eq 0 -and $got -eq $text) { $good++ } else { $diff++; if ($diff -eq 1) { "first wrong run, exit $($p.ExitCode):"; ($got -split "`n") | Select-Object -First 8; Get-Content $e -TotalCount 8 } }
    }
    "${name}: ok $good, hung $hung, wrong $diff"
}

foreach ($s in $M, $C) {
    $d = Join-Path $W $s
    if (-not (Test-Path $d)) { git worktree add -q --detach $d $s }
    Push-Location $d
    "=== $(if ($s -eq $M) { 'main' } else { 'fix' }) $(git rev-parse --short HEAD)"
    $cases = @(@('std_attach_listen', 'tests\cases\std_attach_listen.ail', 'tests\cases\std_attach_listen.out'))
    git show "${C}:tests/native/run/park_child_pipe.ail" | Set-Content -Encoding ascii "$W\park_child_pipe.ail"
    git show "${C}:tests/native/golden/park_child_pipe.out" | Set-Content -Encoding ascii "$W\park_child_pipe.out"
    $cases += , @('park_child_pipe', "$W\park_child_pipe.ail", "$W\park_child_pipe.out")
    foreach ($n in 'proc_run', 'proc_start_flow', 'net_tcp', 'net_refused_fast', 'net_relay', 'net_serve', 'net_h2_mux', 'net_http2_parallel', 'select_one_closed', 'crypto_aead_key', 'chan_select') {
        if (($s -eq $C) -and (Test-Path "tests\native\golden\$n.out")) { $cases += , @($n, "tests\native\run\$n.ail", "tests\native\golden\$n.out") }
    }
    foreach ($k in $cases) {
        $exe = "$W\$($k[0])-$($s.Substring(0, 8)).exe"
        & .\ail.ps1 build $k[1] -o $exe > "$W\build.log" 2>&1
        if (-not (Test-Path $exe)) { "RED build $($k[0])"; Get-Content "$W\build.log" -Tail 25; continue }
        foreach ($park in '1', '') {
            $env:AIL_PARK = $park; if (-not $park) { Remove-Item Env:AIL_PARK -ErrorAction SilentlyContinue }
            Repeat-Run "$($k[0]) $(if ($park) { 'AIL_PARK=1' } else { 'default' })" $exe (Resolve-Path $k[2]).Path $(if ($k[0] -like '*attach*' -or $k[0] -like 'park*') { $Runs } else { 10 })
        }
        Remove-Item Env:AIL_PARK -ErrorAction SilentlyContinue
    }
    Pop-Location
}
