# One AIL on Windows started from Windows PowerShell 5.1 and from PowerShell 7, in turn (ADR 0855, tool.help.1): the command
# word alone works in both, neither takes the CLI the other left for out of date, and the seed download works in a 5.1
# started from inside PowerShell 7, as `ail.cmd` is.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\gate\test-two-shells.ps1 [-Ail DIR] [-Pwsh PWSH.EXE] [-Download]
#
# DIR is a checkout or an unpacked release (default: this checkout). -Download also fetches this checkout's pinned seed into
# a scratch folder. PowerShell 7 is PWSH.EXE, or `pwsh` on PATH. Without one only 5.1 is tested, and the last line says so:
# a release needs the run with both.
param([string]$Ail = '', [string]$Pwsh = '', [switch]$Download)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$root = if ($Ail) { (Resolve-Path $Ail).Path } else { $repo }
$ps1 = Join-Path $root 'ail.ps1'
$cli = Join-Path $root '.native\ail.exe'
$stamp = Join-Path $root '.native\ail.src'
$tmp = Join-Path ([IO.Path]::GetTempPath()) ('ail-two-shells-' + [guid]::NewGuid().ToString('N'))
# What `ail` typed in PowerShell 7 is for an installed AIL: ail.cmd, and in it a 5.1 with PowerShell 7's module path.
$via = Join-Path $tmp 'via.ps1'
if ($Pwsh) { $Pwsh = (Resolve-Path $Pwsh).Path }
else { $found = Get-Command pwsh -ErrorAction SilentlyContinue | Select-Object -First 1; if ($found) { $Pwsh = $found.Source } }
$shells = [ordered]@{}
if ($Pwsh) { $shells['PowerShell 7'] = @($Pwsh, $ps1); $shells['PowerShell 7 through ail.cmd'] = @($Pwsh, $via) }
$shells['Windows PowerShell'] = @('powershell', $ps1)
$script:fails = 0
function Red([string]$what) { $script:fails += 1; Write-Output "RED two-shells: $what" }
function State { "$((Get-Item $cli).LastWriteTimeUtc.Ticks) $(if (Test-Path $stamp) { Get-Content $stamp -TotalCount 1 })" }

# Runs FILE of ARGS with the shell in folder DIR; gives the exit status and both outputs as one text.
function Run-In([string]$shell, [string]$dir, [string[]]$words) {
    $o = [IO.Path]::GetTempFileName(); $e = [IO.Path]::GetTempFileName()
    $line = (@('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File') + $words | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $p = Start-Process $shell -ArgumentList $line -WorkingDirectory $dir -NoNewWindow -PassThru -RedirectStandardOutput $o -RedirectStandardError $e
    $null = $p.Handle; $p.WaitForExit()
    $text = (@(Get-Content $o) + @(Get-Content $e)) -join "`n"
    Remove-Item -Force $o, $e
    [pscustomobject]@{ Status = $p.ExitCode; Text = $text }
}
function Expect([string]$what, $got, [int]$status, [string]$part) {
    if ($got.Status -ne $status) { Red "$what exits $($got.Status), not ${status}: $($got.Text)" }
    elseif ("$($got.Text)".IndexOf($part) -lt 0) { Red "$what does not say '$part': $($got.Text)" }
}

New-Item -ItemType Directory -Path $tmp, (Join-Path $tmp 'empty') | Out-Null
[IO.File]::WriteAllText($via, "& `"$root\ail.cmd`" `$args[0]`r`nexit `$LASTEXITCODE`r`n")
$saved = @{ AIL_NATIVE_FRESH = $env:AIL_NATIVE_FRESH; AIL_ROOT = $env:AIL_ROOT; AIL_COMPILER = $env:AIL_COMPILER }
foreach ($n in $saved.Keys) { Remove-Item "Env:$n" -ErrorAction SilentlyContinue }
try {
    # The first start may build the CLI of a fresh checkout, or write the stamp of a new installation. None after it may.
    Expect '`ail new kit`' (Run-In 'powershell' $tmp @($ps1, 'new', 'kit')) 0 ''
    $kit = Join-Path $tmp 'kit'; $empty = Join-Path $tmp 'empty'
    $settled = State
    foreach ($round in 1, 2) {
        foreach ($name in $shells.Keys) {
            $sh, $script = $shells[$name]
            $said = @{ check = 'ok .'; test = 'passed'; run = 'Hello, world!'; build = '' }
            foreach ($cmd in 'check', 'test', 'run', 'build') {
                Expect "``ail $cmd`` in $name" (Run-In $sh $kit @($script, $cmd)) 0 $said[$cmd]
                if ((State) -ne $settled) { Red "``ail $cmd`` in $name took the CLI for out of date"; $settled = State }
                if ($round -eq 1) { Expect "``ail $cmd`` in $name with no ail.pkg" (Run-In $sh $empty @($script, $cmd)) 2 "usage: ail $cmd FILE|DIR" }
            }
        }
    }
    if ($Download) {
        $outer = if ($Pwsh) { $Pwsh } else { 'powershell' }
        # A tree with nothing but the download script and its pins; PowerShell 7, cmd and 5.1 as `ail test` nests them.
        $rel = Join-Path $tmp 'tree\tools\release'
        New-Item -ItemType Directory -Path $rel | Out-Null
        foreach ($f in 'fetch-seed.ps1', 'SEED_TAG', 'seeds.sha256') { Copy-Item (Join-Path $root "tools\release\$f") $rel }
        [IO.File]::WriteAllText((Join-Path $tmp 'nest.cmd'), "@powershell -NoProfile -ExecutionPolicy Bypass -File `"$rel\fetch-seed.ps1`"`r`n@exit /b %ERRORLEVEL%`r`n")
        [IO.File]::WriteAllText((Join-Path $tmp 'nest.ps1'), "& `"$tmp\nest.cmd`"`r`nexit `$LASTEXITCODE`r`n")
        Expect 'the seed download in a 5.1 under another PowerShell' (Run-In $outer $tmp @("$tmp\nest.ps1")) 0 'installed ail-seed-x86_64-windows.exe'
        if (-not (Test-Path (Join-Path $tmp 'tree\.native\seed.exe'))) { Red 'the download left no seed' }
    }
} finally {
    foreach ($n in $saved.Keys) { if ($null -ne $saved[$n]) { Set-Item "Env:$n" $saved[$n] } }
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
$which = if ($Pwsh) { '(both shells)' } else { '(Windows PowerShell only: no PowerShell 7 here)' }
if ($script:fails -eq 0) { Write-Output "TWO-SHELLS GREEN $which" } else { Write-Output "TWO-SHELLS RED ($($script:fails))" }
exit ([int]($script:fails -gt 0))
