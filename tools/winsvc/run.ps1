# The Windows service test of `os.service` (std.os.6-7, ADR 1517). Run from the
# repository root in an elevated PowerShell (sc.exe create needs an administrator):
#   tools\winsvc\run.ps1 [-Prebuilt PROBE.EXE]
# Builds tools\winsvc\probe.ail (or uses -Prebuilt, a probe built elsewhere, e.g. with
# `ail build --target x86_64-windows` on Linux), installs it as the service `ailsvcprobe` three
# ways (console run, stop request, trap) and prints PASS or FAIL for each.
param([string]$Prebuilt = '')
$ErrorActionPreference = 'Stop'
$root = (Get-Location).Path
$work = Join-Path $env:TEMP 'ail-winsvc'
New-Item -ItemType Directory -Force -Path $work | Out-Null
$exe = Join-Path $work 'probe.exe'
$log = Join-Path $work 'probe.log'
if ($Prebuilt -ne '') {
    Copy-Item -Force $Prebuilt $exe
} else {
    & "$root\ail.ps1" build "$root\tools\winsvc\probe.ail" -o $exe
    if ($LASTEXITCODE -ne 0) { Write-Output 'FAIL build'; exit 1 }
}
$fails = 0
function Check($name, $ok, $detail) {
    if ($ok) { Write-Output "PASS $name" } else { Write-Output "FAIL $name ($detail)"; $script:fails++ }
}
function Remove-Probe {
    sc.exe stop ailsvcprobe 2>&1 | Out-Null
    Start-Sleep -Milliseconds 500
    sc.exe delete ailsvcprobe 2>&1 | Out-Null
    Start-Sleep -Milliseconds 500
}
function Wait-State($want) {
    for ($i = 0; $i -lt 40; $i++) {
        $q = (sc.exe query ailsvcprobe) -join "`n"
        if ($q -match "STATE\s+:\s+\d+\s+$want") { return $q }
        Start-Sleep -Milliseconds 250
    }
    return (sc.exe query ailsvcprobe) -join "`n"
}
Remove-Probe

# 1. From a console the call fails with kind `Other` (`fs.IoKind.Other`) and the program goes on.
Remove-Item -Force -ErrorAction SilentlyContinue $log
& $exe $log wait
$t = if (Test-Path $log) { Get-Content $log -Raw } else { '' }
Check 'console run' ($t -match 'console fs.IoKind.Other') $t

# 2. As a service: RUNNING, then `sc stop` arrives as TERM and the exit code is 0.
Remove-Item -Force -ErrorAction SilentlyContinue $log
sc.exe create ailsvcprobe binPath= "`"$exe`" `"$log`" wait" | Out-Null
sc.exe start ailsvcprobe | Out-Null
$q = Wait-State 'RUNNING'
Check 'service running' ($q -match 'RUNNING') $q
sc.exe stop ailsvcprobe | Out-Null
$q = Wait-State 'STOPPED'
$t = if (Test-Path $log) { Get-Content $log -Raw } else { '' }
Check 'stop reaches TERM' ($t -match 'got TERM') $t
Check 'stopped, exit 0' (($q -match 'STOPPED') -and ($q -match 'WIN32_EXIT_CODE\s+:\s+0\s')) $q
Remove-Probe

# 3. A trap once running: STOPPED with a service-specific exit code 1.
Remove-Item -Force -ErrorAction SilentlyContinue $log
sc.exe create ailsvcprobe binPath= "`"$exe`" `"$log`" trap" | Out-Null
sc.exe start ailsvcprobe | Out-Null
$q = Wait-State 'STOPPED'
Check 'trap shows failed' (($q -match 'STOPPED') -and ($q -match 'WIN32_EXIT_CODE\s+:\s+1066') -and ($q -match 'SERVICE_EXIT_CODE\s+:\s+1\s')) $q
Remove-Probe

if ($fails -eq 0) { Write-Output 'WINSVC GREEN' } else { Write-Output "WINSVC RED ($fails)" ; exit 1 }
