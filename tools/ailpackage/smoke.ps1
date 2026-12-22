# Makes a real package of tests\cases\packages\package_app on this Windows machine and checks it: the files are there,
# the starting program has the version and an icon, and the program starts from the unpacked archive with its hosts
# and files. From the repository root:
#   tools\ailpackage\smoke.ps1
# It signs nothing, installs nothing and sends nothing anywhere.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$tmp = Join-Path $env:TEMP ('ail-package-smoke-' + [Guid]::NewGuid().ToString('N'))
function Fail([string]$why) { [Console]::Error.WriteLine("ailpackage smoke: FAIL: $why"); exit 1 }
New-Item -ItemType Directory -Force -Path $tmp | Out-Null
try {
    Copy-Item -Recurse (Join-Path $root 'tests\cases\packages\package_app') (Join-Path $tmp 'src')
    & (Join-Path $root 'ail.ps1') package (Join-Path $tmp 'src') --out (Join-Path $tmp 'dist')
    if ($LASTEXITCODE -ne 0) { Fail "ail package exited $LASTEXITCODE" }
    Expand-Archive (Join-Path $tmp 'dist\night-garden-1.2-windows-x64.zip') (Join-Path $tmp 'got')
    $dir = Join-Path $tmp 'got\night-garden-1.2-windows-x64'
    $exe = Join-Path $dir 'Night Garden.exe'
    foreach ($f in 'app\night_garden.exe', 'app\AILAppHost.exe', 'app\ail-audio-host.exe', 'app\icon.png', 'app\files\assets\map.json', 'app\install.ps1', 'Install.cmd', 'Remove.cmd', 'README.txt') {
        if (-not (Test-Path (Join-Path $dir $f))) { Fail "$f is missing" }
    }
    $v = (Get-Item $exe).VersionInfo
    if ($v.FileVersion -ne '1.2.0.0' -or $v.ProductName -ne 'Night Garden') { Fail "version resource: $($v.FileVersion) $($v.ProductName)" }
    Add-Type -AssemblyName System.Drawing
    if (-not [System.Drawing.Icon]::ExtractAssociatedIcon($exe)) { Fail 'no icon' }
    $errors = $null
    [System.Management.Automation.Language.Parser]::ParseFile((Join-Path $dir 'app\install.ps1'), [ref]$null, [ref]$errors) | Out-Null
    if ($errors.Count -gt 0) { Fail "install.ps1: $($errors[0].Message)" }
    # A failure shows a message box, so a program that has not ended after 30 seconds failed.
    $p = Start-Process $exe -ArgumentList '--check' -PassThru
    if (-not $p.WaitForExit(30000)) { $p.Kill(); Fail 'the program did not start and end' }
    if ($p.ExitCode -ne 0) { Fail "the program exited $($p.ExitCode)" }
    'ailpackage smoke: ok'
} finally {
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
