# Checks the menu bar, dropped files and web fonts of the Windows host (std.app.50, std.app.51, std.app.3) from inside the window's own
# process. Needs no screen and nobody signed in. Leaves a picture of the window in build\menu-bar.png.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\window-test.ps1
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path $csc)) { Write-Output 'window test: csc.exe (.NET Framework 4) is missing'; exit 2 }
$build = Join-Path $here 'build'
New-Item -ItemType Directory -Force $build | Out-Null
$exe = Join-Path $build 'WindowTest.exe'
& $csc /nologo /unsafe /platform:x64 /main:WindowTest "/out:$exe" /r:System.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll `
    (Join-Path $here 'Host.cs') (Join-Path $here 'WindowTest.cs')
if ($LASTEXITCODE -ne 0) { Write-Output 'window test: RED the build failed'; exit 1 }
& $exe (Join-Path $build 'menu-bar.png')
if ($LASTEXITCODE -ne 0) { exit 1 }
# Web fonts again (std.app.3), in a process of its own for each order.
foreach ($n in 1..6) {
    $said = & $exe fonts $n
    if ($LASTEXITCODE -ne 0) { $said | Write-Output; Write-Output "window test: RED web fonts, start $n"; exit 1 }
}
Write-Output 'window test: GREEN web fonts in 6 more starts'
exit 0
