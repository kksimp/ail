# Checks the window size request (std.app.35, ADR 1405) and AIL_APP_SHOT on the Windows host:
# one `view` line with "size":{"w":500,"h":300}, then the same with AIL_APP_SIZE=700x400 (which
# must win), then one with no size (1000x720). Each must write a PNG of the whole window, and
# the widths must grow in that order by about the points asked for.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\shot-check.ps1
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here 'build\AILAppHost.exe'
if (-not (Test-Path $exe)) { Write-Output 'shot-check: build the host first (run.ps1)'; exit 2 }
Add-Type -AssemblyName System.Drawing
$tmp = Join-Path $env:TEMP ('ail-shot-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $tmp | Out-Null
$body = '"title":"shot","focus":"","tree":{"kind":"Canvas","id":"c","w":0,"h":0,"ops":[{"kind":"Fill","x":0,"y":0,"w":4000,"h":4000,"color":2105376}]}}'
$sized = '{"v":1,"t":"view","size":{"w":500,"h":300},' + $body
$plain = '{"v":1,"t":"view",' + $body

function Shot($name, $line, $size) {
    $png = Join-Path $tmp "$name.png"
    $psi = New-Object System.Diagnostics.ProcessStartInfo $exe
    $psi.UseShellExecute = $false
    $psi.RedirectStandardInput = $true
    $psi.EnvironmentVariables['AIL_APP_SHOT'] = $png
    $psi.EnvironmentVariables['AIL_APP_SHOT_EXIT'] = '1'
    if ($size) { $psi.EnvironmentVariables['AIL_APP_SIZE'] = $size }
    $p = [System.Diagnostics.Process]::Start($psi)
    $p.StandardInput.WriteLine($line); $p.StandardInput.Flush()
    if (-not $p.WaitForExit(15000)) { $p.Kill(); Write-Output "shot-check: RED ${name}: the host did not exit"; exit 1 }
    if (-not (Test-Path $png)) { Write-Output "shot-check: RED ${name} wrote no PNG"; exit 1 }
    $img = [System.Drawing.Image]::FromFile($png)
    $r = @($img.Width, $img.Height)
    $img.Dispose()
    Write-Host "shot-check: $name $($r[0])x$($r[1]) pixels"
    return ,$r
}
$a = Shot 'asked' $sized $null
$e = Shot 'env' $sized '700x400'
$n = Shot 'none' $plain $null
# The window frame adds the same amount each time, and a point is `scale` pixels.
if (-not ($a[0] -lt $e[0] -and $e[0] -lt $n[0])) { Write-Output 'shot-check: RED widths do not grow 500 < 700 < 1000'; exit 1 }
$scale = ($n[0] - $a[0]) / 500.0
if ([Math]::Abs(($e[0] - $a[0]) - 200 * $scale) -gt 4 -or [Math]::Abs(($e[1] - $a[1]) - 100 * $scale) -gt 4) { Write-Output 'shot-check: RED the sizes are not 500x300, 700x400 and 1000x720 points'; exit 1 }
Remove-Item -Recurse -Force $tmp
Write-Output 'shot-check: GREEN'
