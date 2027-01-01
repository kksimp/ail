# The Windows twin of test-install.sh:
#   powershell -ExecutionPolicy Bypass -File tools\release\test-install.ps1 DIST
# DIST holds the Windows zip and SHA256SUMS. Everything goes into a temporary folder; PATH is left alone.
param([Parameter(Mandatory = $true)][string]$Dist)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot)
$tag = 'v' + "$(Get-Content (Join-Path $root 'tools\release\VERSION') -TotalCount 1)".Trim()
$file = "ail-$tag-windows-x64.zip"
$t = Join-Path ([IO.Path]::GetTempPath()) ([IO.Path]::GetRandomFileName())
$srv = Join-Path $t "srv\$tag"
New-Item -ItemType Directory -Force -Path $srv, (Join-Path $t 'run') | Out-Null
Copy-Item (Join-Path $Dist $file), (Join-Path $Dist 'SHA256SUMS') $srv
$env:AIL_BASE_URL = Join-Path $t 'srv'
$env:AIL_INSTALL_DIR = Join-Path $t 'inst'
$env:AIL_NO_PATH = '1'
$env:AIL_CACHE_DIR = Join-Path $t 'cache'
$installer = Join-Path $root 'install.ps1'
$ail = Join-Path $t 'inst\bin\ail.cmd'
function Fail([string]$why) { throw "test-install: FAILED: $why" }
function Install {
    $p = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $script:log = & powershell -NoProfile -ExecutionPolicy Bypass -File $installer 2>&1 | Out-String
    $script:rc = $LASTEXITCODE; $ErrorActionPreference = $p
}
# The install fails, says $text, and the installed toolchain still runs.
function Refused([string]$what, [string]$text) {
    Install
    if ($script:rc -eq 0) { Fail "$what was installed" }
    if (($script:log -replace '\s+', ' ') -notlike "*$text*") { Fail "${what}: the message doesn't say '$text': $($script:log)" }
    & $ail --version | Out-Null
    if ($LASTEXITCODE -ne 0) { Fail "$what broke the installed toolchain" }
}
try {
    Install; if ($script:rc -ne 0) { Fail "the first install: $($script:log)" }
    Install; if ($script:rc -ne 0) { Fail "the second install: $($script:log)" }
    Push-Location (Join-Path $t 'run')
    try {
        $v = "$(& $ail --version)"
        if ($v -notlike "ail $($tag.Substring(1)) ($tag*") { Fail "ail --version says $v" }
        & $ail new hello | Out-Null; if ($LASTEXITCODE -ne 0) { Fail 'ail new hello' }
        $out = "$(& $ail run hello)"; if ($out -ne 'Hello, world!') { Fail "ail run hello printed $out" }
        # The installer built the hosts of std.app and std.audio, so a first app starts (ADR 1898).
        foreach ($h in 'app-host\windows\build\AILAppHost.exe', 'audio-host\windows\build\ail-audio-host.exe') {
            if (-not (Test-Path -LiteralPath (Join-Path $t "inst\versions\$tag\tools\$h"))) { Fail "no $h after the install" }
        }
        # tool.help.1: alone, each means the package here.
        Push-Location hello
        try {
            foreach ($c in 'check', 'test', 'run', 'build') { & $ail $c | Out-Null; if ($LASTEXITCODE -ne 0) { Fail "a bare ail $c" } }
        } finally { Pop-Location }
        # PowerShell 7 (ail.ps1 by name) and then Windows PowerShell (ail.cmd) on one install: no rebuild of the CLI.
        if (Get-Command pwsh -ErrorAction SilentlyContinue) {
            $ps1 = Join-Path $t "inst\versions\$tag\ail.ps1"
            $cli = Join-Path $t "inst\versions\$tag\.native\ail.exe"
            $built = (Get-Item -LiteralPath $cli).LastWriteTimeUtc
            & pwsh -NoProfile -ExecutionPolicy Bypass -File $ps1 check hello | Out-Null
            if ($LASTEXITCODE -ne 0) { Fail 'ail.ps1 check under pwsh' }
            & $ail check hello | Out-Null
            if ($LASTEXITCODE -ne 0 -or (Get-Item -LiteralPath $cli).LastWriteTimeUtc -ne $built) { Fail 'the CLI was rebuilt after pwsh' }
        }
        # The PATH advice names the installer's bin, which an upgrade keeps, not the version's own folder.
        $advice = "$(& $ail doctor --path)"
        if ($advice -notlike '*\inst\bin;*') { Fail "ail doctor --path says $advice" }
        $p = $env:Path; $env:Path = (Join-Path $t 'inst\bin') + ";$p"
        $doctor = & $ail doctor | Out-String; $env:Path = $p
        if ($doctor -notmatch '(?m)^ok\s+path:') { Fail "ail doctor doesn't take the installed ail for its own: $doctor" }
    } finally { Pop-Location }
    $zip = Join-Path $srv $file
    $good = [IO.File]::ReadAllBytes($zip)
    [IO.File]::WriteAllBytes($zip, $good[0..99999]); Refused 'a cut download' 'nothing installed'
    Remove-Item $zip; Refused 'a missing archive' 'Cannot find path'
    [IO.File]::WriteAllBytes($zip, $good)
    Set-Content (Join-Path $srv 'SHA256SUMS') 'nothing'; Refused 'an archive with no hash' 'no line'
    Remove-Item (Join-Path $srv 'SHA256SUMS'); Refused 'a missing SHA256SUMS' 'Cannot find path'
    Write-Host 'test-install: all passed'
} finally {
    Remove-Item -Recurse -Force $t -ErrorAction SilentlyContinue
}
