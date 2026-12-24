# Tests on Windows that .\ail.ps1 rebuilds the native CLI when the compiler and std sources are not the ones it was
# built from, and only then (ADR 0855). The twin of test-stale-cli.sh, but on the real tree: it costs two builds of
# the CLI. It changes one file's write time and puts it back; no file's content changes.
#
#   powershell -ExecutionPolicy Bypass -File tools\gate\test-stale-cli.ps1
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$ail = Join-Path $root 'ail.ps1'
$cli = Join-Path $root '.native\ail.exe'
$src = Join-Path $root '.native\ail.src'
$probe = Join-Path $root 'compiler\main.ail'
$hello = Join-Path $root 'examples\hello.ail'
$script:fails = 0
function Red([string]$what) { $script:fails += 1; Write-Output "RED stale-cli: $what" }
function Start-Ail {
    & powershell -NoProfile -ExecutionPolicy Bypass -File $ail check $hello | Out-Null
    if ($LASTEXITCODE -ne 0) { Red "ail.ps1 check failed (exit $LASTEXITCODE)" }
}
function Cli-Time { (Get-Item $cli).LastWriteTimeUtc.Ticks }
function Expect([string]$what, [bool]$rebuilt, [long]$before) {
    $now = Cli-Time
    if ($rebuilt -and $now -eq $before) { Red "${what}: the CLI was not rebuilt" }
    if (-not $rebuilt -and $now -ne $before) { Red "${what}: the CLI was rebuilt" }
}
$keep = (Get-Item $probe).LastWriteTimeUtc
$old = [DateTime]::new(2001, 1, 1, 0, 0, 0, [DateTimeKind]::Utc)
$savedFresh = $env:AIL_NATIVE_FRESH
$env:AIL_NATIVE_FRESH = ''
try {
    Start-Ail
    if (-not (Test-Path $src)) { Red 'the first start leaves .native\ail.src' }
    $t = Cli-Time
    $watch = [Diagnostics.Stopwatch]::StartNew()
    Start-Ail
    Write-Output "a settled start: $($watch.ElapsedMilliseconds) ms"
    Expect 'a second start' $false $t
    # An older write time: no file is newer than the CLI, so file times alone would keep it.
    (Get-Item $probe).LastWriteTimeUtc = $old
    Start-Ail
    Expect 'a source with another write time' $true $t
    $t = Cli-Time
    Start-Ail
    Expect 'the start after that' $false $t
    # AIL_NATIVE_FRESH=1 skips the comparison; the tree is then put back as the CLI was built from, so nothing is stale.
    (Get-Item $probe).LastWriteTimeUtc = $keep
    $env:AIL_NATIVE_FRESH = '1'
    Start-Ail
    Expect 'AIL_NATIVE_FRESH=1' $false $t
    $env:AIL_NATIVE_FRESH = ''
    Start-Ail
    Expect 'the tree put back' $true $t
    $t = Cli-Time
    # A CLI from before the hash was kept: file times decide once, and it gets its hash.
    Remove-Item -Force $src
    Start-Ail
    Expect 'no hash, nothing newer' $false $t
    if (-not (Test-Path $src)) { Red 'a kept CLI gets its hash' }
} finally {
    (Get-Item $probe).LastWriteTimeUtc = $keep
    $env:AIL_NATIVE_FRESH = $savedFresh
}
if ($script:fails -eq 0) { Write-Output 'STALE-CLI GREEN' } else { Write-Output "STALE-CLI RED ($($script:fails))" }
exit $script:fails
