# Checks that the Windows host still shows a 3-D picture after its view was resized (std.gfx3d.35, ADR 1902), with the lines of a
# program from before ADR 1902 and of one after it. Needs the built host (run.ps1), no graphics card, no screen and nobody signed in.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\keep-check.ps1
$here = $PSScriptRoot
$build = Join-Path $here 'build'
$hostExe = Join-Path $build 'AILAppHost.exe'
if (-not (Test-Path $hostExe)) { Write-Output 'keep check: build the host first (run.ps1)'; exit 2 }
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path $csc)) { Write-Output 'keep check: csc.exe (.NET Framework 4) is missing'; exit 2 }
$exe = Join-Path $build 'KeepCheck.exe'
& $csc /nologo /optimize /platform:x64 "/out:$exe" /r:System.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll (Join-Path $here 'KeepCheck.cs')
if ($LASTEXITCODE -ne 0) { Write-Output 'keep check: RED the build failed'; exit 1 }
foreach ($kind in 'plain', 'keep') {
    & $exe $hostExe $kind 12
    if ($LASTEXITCODE -ne 0) { Write-Output "keep check: RED the 3-D picture after a resize, $kind"; exit 1 }
}
Write-Output 'keep check: GREEN'
exit 0
