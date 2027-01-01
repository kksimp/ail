# Install AIL on Windows (x86-64). In PowerShell:
#
#   irm https://raw.githubusercontent.com/kksimp/ail/main/install.ps1 | iex
#
# It downloads the ready-built release, checks its SHA-256 and unpacks it under %LOCALAPPDATA%\Programs\ail. It asks
# nothing and needs no administrator.
#   $env:AIL_VERSION = 'v0.3.1'   the release to install
#   $env:AIL_INSTALL_DIR = 'DIR'  where to install
#   $env:AIL_NO_PATH = '1'        don't add DIR\bin to your user PATH
#   $env:AIL_BASE_URL = 'URL'     download from URL/VERSION/ (a mirror or a folder)
# To remove AIL: delete that folder (and the build cache %LOCALAPPDATA%\ail) and its bin entry in your user PATH.

# A script block, so that `irm ... | iex` leaves no variables behind in the caller's session.
& {
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'  # Windows PowerShell 5.1 downloads many times slower with the progress bar.
$DefaultVersion = 'v0.3.1'

$version = if ($env:AIL_VERSION) { $env:AIL_VERSION } else { $DefaultVersion }
if (-not $version.StartsWith('v')) { $version = "v$version" }
$dir = if ($env:AIL_INSTALL_DIR) { $env:AIL_INSTALL_DIR } else { Join-Path $env:LOCALAPPDATA 'Programs\ail' }
$base = if ($env:AIL_BASE_URL) { $env:AIL_BASE_URL } else { 'https://github.com/kksimp/ail/releases/download' }
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

$arch = if ($env:PROCESSOR_ARCHITEW6432) { $env:PROCESSOR_ARCHITEW6432 } else { $env:PROCESSOR_ARCHITECTURE }
if ($arch -eq 'ARM64') { Write-Host 'install: Windows on ARM is untested; installing the x86-64 build.' }
elseif ($arch -ne 'AMD64') { throw "install: no ready-built AIL for Windows on $arch" }

$name = "ail-$version"
$file = "$name-windows-x64.zip"
$tmp = Join-Path ([IO.Path]::GetTempPath()) ([IO.Path]::GetRandomFileName())
New-Item -ItemType Directory -Path $tmp | Out-Null
try {
    Write-Host "install: downloading $file ..."
    foreach ($f in $file, 'SHA256SUMS') {
        # AIL_BASE_URL may also be a folder (an offline install, or a test).
        if (Test-Path -LiteralPath $base -PathType Container) { Copy-Item (Join-Path $base "$version\$f") (Join-Path $tmp $f) }
        elseif (Get-Command -CommandType Application curl.exe -ErrorAction SilentlyContinue) {
            # curl stops a download that gets no byte for 60 s; Invoke-WebRequest can wait on one for ever.
            & curl.exe -fsSL --retry 3 --connect-timeout 20 --speed-limit 1 --speed-time 60 -o (Join-Path $tmp $f) "$base/$version/$f"
            if ($LASTEXITCODE -ne 0) { throw "install: can't download $base/$version/$f (curl status $LASTEXITCODE)" }
        }
        else { Invoke-WebRequest -UseBasicParsing "$base/$version/$f" -OutFile (Join-Path $tmp $f) }
    }
    $want = Get-Content (Join-Path $tmp 'SHA256SUMS') | ForEach-Object { $p = -split $_; if ($p.Count -eq 2 -and $p[1] -eq $file) { $p[0] } }
    if (-not $want) { throw "install: SHA256SUMS has no line for $file" }
    # Not Get-FileHash: Windows PowerShell 5.1 started from inside PowerShell 7 can't load that command.
    $in = [System.IO.File]::OpenRead((Join-Path $tmp $file))
    try { $got = [BitConverter]::ToString([System.Security.Cryptography.SHA256]::Create().ComputeHash($in)) -replace '-', '' } finally { $in.Dispose() }
    if ($got -ne $want) { throw "install: the download's SHA-256 is $got, not $want; nothing installed" }

    $versions = Join-Path $dir 'versions'
    $bin = Join-Path $dir 'bin'
    New-Item -ItemType Directory -Force -Path $versions, $bin | Out-Null
    $new = Join-Path $versions '.new'
    if (Test-Path $new) { Remove-Item -Recurse -Force $new }
    Expand-Archive -Path (Join-Path $tmp $file) -DestinationPath $new
    $target = Join-Path $versions $version
    if (Test-Path $target) { Remove-Item -Recurse -Force $target }
    Move-Item (Join-Path $new $name) $target
    Remove-Item -Recurse -Force $new

    # The hosts of std.app and std.audio are built here with the C# compiler that is part of Windows, so a first app
    # starts (ADR 1898). AIL works without them; `ail doctor` shows the commands to build them later.
    $ErrorActionPreference = 'Continue'
    foreach ($h in 'app-host', 'audio-host') {
        & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $target "tools\$h\windows\run.ps1")
        if ($LASTEXITCODE -ne 0) { Write-Host "install: the $h was not built (see ail doctor); everything else works" }
    }
    $ErrorActionPreference = 'Stop'

    # Only a .cmd goes on PATH: PowerShell would pick an ail.ps1 first, and the execution policy may refuse it.
    $shim = "@`"%~dp0..\versions\$version\ail.cmd`" %*`r`n"
    [IO.File]::WriteAllText((Join-Path $bin 'ail.cmd'), $shim, [Text.Encoding]::Default)
    $shown = & (Join-Path $bin 'ail.cmd') --version
    if ($LASTEXITCODE -ne 0) { throw 'install: the installed toolchain does not run' }
    Write-Host "install: $shown in $dir"

    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    if ($env:AIL_NO_PATH) {
        Write-Host "install: put $bin on your PATH"
    } else {
        if (-not (($userPath -split ';') -contains $bin)) {
            $newPath = if ($userPath) { "$bin;$userPath" } else { $bin }
            [Environment]::SetEnvironmentVariable('Path', $newPath, 'User')
            Write-Host "install: added $bin to your PATH; new terminals see it"
        }
        if (-not (($env:Path -split ';') -contains $bin)) { $env:Path = "$bin;$env:Path" }
    }
    Write-Host 'install: run: ail new hello'
} finally {
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
}
