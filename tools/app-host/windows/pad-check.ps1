# Checks how the Windows host reads a PlayStation pad's reports (std.gfx.11), with sample reports: no pad, screen or host run.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\pad-check.ps1
$here = $PSScriptRoot
$build = Join-Path $here 'build'
New-Item -ItemType Directory -Force $build | Out-Null
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path $csc)) { Write-Output 'pad check: csc.exe (.NET Framework 4) is missing'; exit 2 }
$exe = Join-Path $build 'PadCheck.exe'
& $csc /nologo /optimize /unsafe /platform:x64 /target:exe /main:PadCheck "/out:$exe" /r:System.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll (Join-Path $here 'Host.cs') (Join-Path $here 'PadCheck.cs')
if ($LASTEXITCODE -ne 0) { Write-Output 'pad check: RED the build failed'; exit 1 }
& $exe
exit $LASTEXITCODE
