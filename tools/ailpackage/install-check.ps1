# Checks what Install.cmd and Remove.cmd of a Windows package do (tool.package.3) on this machine: a first install, a
# newer version over it, the app running, a file of it in use, a stopped install and a copy that fails. From the
# repository root:
#   tools\ailpackage\install-check.ps1
# It makes its own package, "AIL Install Check", installs it below a folder of its own in TEMP and ends only the
# programs it started. Its Start menu entry is gone when it ends. With -Package DIR it uses that unpacked package.
param([string]$Package = '')
$ErrorActionPreference = 'Stop'
$tmp = Join-Path $env:TEMP ('ail install check ' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$name = 'AIL Install Check'
$id = 'org.ail-lang.install-check'
$link = Join-Path ([Environment]::GetFolderPath('Programs')) "$name.lnk"
$local = $env:LOCALAPPDATA
$started = @()
$script:bad = 0
$wine = Test-Path 'HKCU:\Software\Wine'

function Check([string]$what, [bool]$ok) {
    if ($ok) { "ok    $what" } else { "WRONG $what"; $script:bad += 1 }
}

# Runs a .cmd as a script does and gives its exit status and output; one that waits for a key counts as status -1.
function Run-Cmd([string]$file, [string]$in) {
    $o = Join-Path $tmp 'out.txt'
    $e = Join-Path $tmp 'err.txt'
    $p = Start-Process cmd.exe -ArgumentList "/c `"`"$file`"`"" -WorkingDirectory $in -PassThru -NoNewWindow -RedirectStandardOutput $o -RedirectStandardError $e
    $null = $p.Handle
    if (-not $p.WaitForExit(120000)) { $p.Kill(); return @{ code = -1; text = 'it did not end' } }
    $p.WaitForExit()
    @{ code = $p.ExitCode; text = ((Get-Content -Raw $o), (Get-Content -Raw $e)) -join '' }
}

# Every file below $dir with its size, and the version it says it is.
function Tree([string]$dir) {
    if (-not (Test-Path -LiteralPath $dir)) { return 'none' }
    (Get-ChildItem -Recurse -Force -File -LiteralPath $dir | ForEach-Object { "$($_.FullName.Substring($dir.Length)) $($_.Length)" } | Sort-Object) -join "`n"
}

function Start-Hold([string]$exe, [string]$in) {
    $p = Start-Process $exe -ArgumentList '-n', '600', '127.0.0.1' -WorkingDirectory $in -PassThru -WindowStyle Hidden
    Start-Sleep -Seconds 1
    $p
}

New-Item -ItemType Directory -Force -Path $tmp | Out-Null
try {
    if ($Package -eq '') {
        $root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
        $src = Join-Path $tmp 'src'
        Copy-Item -Recurse (Join-Path $root 'tests\cases\packages\package_app') $src
        $pkg = Join-Path $src 'ail.pkg'
        $text = (Get-Content -Raw $pkg).Replace('"Night Garden"', "`"$name`"").Replace('com.example.night-garden', $id)
        [IO.File]::WriteAllText($pkg, $text)
        & (Join-Path $root 'ail.ps1') package $src --out (Join-Path $tmp 'dist') | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "ail package exited $LASTEXITCODE" }
        $Package = (Get-ChildItem -Directory (Join-Path $tmp 'dist'))[0].FullName
    }
    if (Test-Path -LiteralPath $link) { throw "$link is there already" }
    $env:LOCALAPPDATA = Join-Path $tmp 'local'
    New-Item -ItemType Directory -Force -Path $env:LOCALAPPDATA | Out-Null
    $to = Join-Path $env:LOCALAPPDATA "Programs\$id"
    foreach ($v in 1, 2) {
        Copy-Item -Recurse -LiteralPath $Package -Destination (Join-Path $tmp "v$v")
        Set-Content (Join-Path $tmp "v$v\app\only$v.txt") ('x' * $v)
        # A program that keeps running, among the app's own.
        Copy-Item (Join-Path $env:SystemRoot 'System32\ping.exe') (Join-Path $tmp "v$v\app\hold.exe")
    }
    $v1 = Tree (Join-Path $tmp 'v1')
    $v2 = Tree (Join-Path $tmp 'v2')

    $r = Run-Cmd (Join-Path $tmp 'v1\Install.cmd') $tmp
    Check "a first install ends with 0 ($($r.code))" ($r.code -eq 0)
    Check 'it installs every file' ((Tree $to) -eq $v1)
    Check 'it is in the Start menu' (Test-Path -LiteralPath $link)

    $hold = Start-Hold (Join-Path $to 'app\hold.exe') $tmp
    $started += $hold
    foreach ($c in (Join-Path $tmp 'v2\Install.cmd'), (Join-Path $to 'Remove.cmd')) {
        $what = Split-Path -Leaf $c
        $r = Run-Cmd $c $tmp
        Check "$what while the app runs ends with 1 ($($r.code))" ($r.code -eq 1)
        Check "$what says that it runs" ($r.text -match 'is running: hold')
        Check "$what changes nothing" ((Tree $to) -eq $v1 -and (Test-Path -LiteralPath $link))
        Check "$what leaves the app running" (-not $hold.HasExited)
    }
    $hold.Kill()
    $hold.WaitForExit()

    # Wine moves a folder that has an open file.
    if (-not $wine) {
        $open = [IO.File]::Open((Join-Path $to 'app\only1.txt'), 'Open', 'Read', 'None')
        foreach ($c in (Join-Path $tmp 'v2\Install.cmd'), (Join-Path $to 'Remove.cmd')) {
            $what = Split-Path -Leaf $c
            $r = Run-Cmd $c $tmp
            Check "$what with a file of the app open ends with 1 ($($r.code))" ($r.code -eq 1)
            Check "$what says so" ($r.text -match 'is in use')
            Check "$what then changes nothing" ((Test-Path -LiteralPath $link) -and (Test-Path (Join-Path $to 'app\hold.exe')) -and -not (Test-Path (Join-Path $to 'app\only2.txt')))
        }
        $open.Close()
    }
    Check 'the app is whole after that' ((Tree $to) -eq $v1)

    $open = [IO.File]::Open((Join-Path $tmp 'v2\app\only2.txt'), 'Open', 'Read', 'None')
    $r = Run-Cmd (Join-Path $tmp 'v2\Install.cmd') $tmp
    $open.Close()
    Check "a copy that fails ends with 1 ($($r.code))" ($r.code -eq 1)
    Check 'it leaves the old version whole' ((Tree $to) -eq $v1 -and -not (Test-Path "$to~new") -and -not (Test-Path "$to~old"))

    $r = Run-Cmd (Join-Path $tmp 'v2\Install.cmd') (Join-Path $tmp 'v2')
    Check "a newer version over an older one ends with 0 ($($r.code))" ($r.code -eq 0)
    Check 'only the newer one is left' ((Tree $to) -eq $v2 -and -not (Test-Path "$to~new") -and -not (Test-Path "$to~old"))

    # As when an install is stopped between its two moves.
    [IO.Directory]::Move($to, "$to~old")
    New-Item -ItemType Directory "$to~new" | Out-Null
    $open = [IO.File]::Open((Join-Path $tmp 'v1\app\only1.txt'), 'Open', 'Read', 'None')
    $r = Run-Cmd (Join-Path $tmp 'v1\Install.cmd') $tmp
    $open.Close()
    Check 'after a stopped install the old version comes back' ((Tree $to) -eq $v2)

    # Wine keeps a .cmd open while it runs, so there it can't delete itself.
    $own = if ($wine) { Join-Path $tmp 'v2' } else { $to }
    $r = Run-Cmd (Join-Path $own 'Remove.cmd') $own
    Check "Remove.cmd from the app's own folder ends with 0 ($($r.code))" ($r.code -eq 0)
    Check 'the folder is gone' (-not (Test-Path -LiteralPath $to) -and @(Get-ChildItem -Force (Split-Path $to)).Count -eq 0)
    Check 'the Start menu entry is gone' (-not (Test-Path -LiteralPath $link))
    Check "it says nothing else ($($r.text.Trim()))" ($r.text.Trim() -eq "$name is removed")
    $r = Run-Cmd (Join-Path $tmp 'v1\Remove.cmd') $tmp
    Check "removing what is not there ends with 0 ($($r.code))" ($r.code -eq 0)

    # A script that calls them goes on, in its own folder, with their exit status.
    $call = Join-Path $tmp 'call.cmd'
    [IO.File]::WriteAllText($call, "@call `"$tmp\v1\Install.cmd`" >nul`r`n@echo first %errorlevel% %CD%`r`n@cd /d `"$own`"`r`n@call `"$own\Remove.cmd`" >nul`r`n@echo then %errorlevel%`r`n@exit /b 7`r`n")
    $r = Run-Cmd $call $tmp
    Check "a script that calls both goes on after each ($($r.text.Trim()))" ($r.code -eq 7 -and ($r.text -replace '\s+', ' ').Trim() -eq "first 0 $tmp then 0")
    Check 'the folder is gone again' (-not (Test-Path -LiteralPath $to))
} finally {
    foreach ($p in $started) { if (-not $p.HasExited) { $p.Kill() } }
    if ($env:LOCALAPPDATA -ne $local) {
        $env:LOCALAPPDATA = $local
        if (Test-Path -LiteralPath $link) { Remove-Item -LiteralPath $link }
    }
    Remove-Item -Recurse -Force -LiteralPath $tmp -ErrorAction SilentlyContinue
}
if ($script:bad -gt 0) { [Console]::Error.WriteLine("install check: $($script:bad) WRONG"); exit 1 }
'install check: ok'
