# Checks how the host draws a mapped picture (std.gfx.8, std.gfx3d.36) and what it costs, into pictures in
# memory: no window opens, so it needs no visible desktop.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\draw-check.ps1
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path $csc)) { Write-Output 'draw check: csc.exe (.NET Framework 4) is missing'; exit 2 }
$build = Join-Path $here 'build'
New-Item -ItemType Directory -Force $build | Out-Null
$exe = Join-Path $build 'DrawCheck.exe'
& $csc /nologo /optimize /unsafe /platform:x64 /main:DrawCheck "/out:$exe" /r:System.dll /r:System.Core.dll `
    /r:System.Drawing.dll /r:System.Windows.Forms.dll (Join-Path $here 'Host.cs') (Join-Path $here 'DrawCheck.cs')
if ($LASTEXITCODE -ne 0) { Write-Output 'draw check: RED the build failed'; exit 1 }
& $exe
exit $LASTEXITCODE
