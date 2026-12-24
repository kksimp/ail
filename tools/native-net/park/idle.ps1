# kksimp/ail#3208 on Windows: idle context switches and wake times, this tree against the same tree with main's
# park.ail, then the task cases. Parking is off on Windows by default, so everything here runs with AIL_PARK=1.
# Usage, from the repository root: powershell -ExecutionPolicy Bypass -File tools\native-net\park\idle.ps1
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..\..\..')
$P = 'compiler\rt\native\park.ail'
$d = Join-Path $env:TEMP "idle3208-$PID"
New-Item -ItemType Directory -Force $d | Out-Null
Copy-Item $P "$d\park.new"
$env:AIL_FIX = '0'
try {
    git fetch -q origin main
    $base = (git merge-base HEAD origin/main).Trim()
    foreach ($b in 'old', 'new') {
        if ($b -eq 'old') { cmd /c "git show ${base}:compiler/rt/native/park.ail > $P" }
        else { Copy-Item "$d\park.new" $P -Force }
        .\ail.ps1 build tools\native-net\park\idle.ail -o "$d\idle$b.exe"
        .\ail.ps1 build tools\native-net\park\wake.ail -o "$d\wake$b.exe"
    }
    $env:AIL_PARK = '1'
    foreach ($b in 'old', 'new') {
        Write-Output "== ${b}: idle"
        $proc = Start-Process "$d\idle$b.exe" -PassThru -NoNewWindow -RedirectStandardOutput "$d\idle.txt"
        Start-Sleep 3
        $c = Get-Counter "\Thread(idle$b*)\Context Switches/sec" -SampleInterval 4
        $sum = ($c.CounterSamples | Where-Object { $_.InstanceName -notlike '_total*' } | Measure-Object CookedValue -Sum).Sum
        Write-Output ("{0:N0} context switches a second" -f $sum)
        $proc.WaitForExit()
        Write-Output "== ${b}: wake times"
        & "$d\wake$b.exe"
    }
    Write-Output "== task cases, free schedule (no DIFF line is a pass)"
    $skip = Get-Content tests\cases\fixed_order.txt
    $n = 0
    foreach ($f in Get-ChildItem tests\cases\conc_*.ail) {
        $o = $f.FullName -replace '\.ail$', '.out'
        if ($skip -contains $f.BaseName -or -not (Test-Path $o)) { continue }
        $ErrorActionPreference = 'Continue'
        .\ail.ps1 build $f.FullName -o "$d\tc.exe" *> $null
        $built = $LASTEXITCODE -eq 0
        if ($built) {
            $n++
            $want = (Get-Content $o) -join "`n"
            foreach ($t in '1', '') {
                $env:AIL_THREADS = $t
                $got = (& "$d\tc.exe" 2>$null) -join "`n"
                if ($got -cne $want) { Write-Output "DIFF $($f.BaseName) AIL_THREADS=$t" }
            }
            $env:AIL_THREADS = ''
        }
        $ErrorActionPreference = 'Stop'
    }
    Write-Output "ran $n cases"
} finally {
    Copy-Item "$d\park.new" $P -Force
    Remove-Item -Recurse -Force $d
}
