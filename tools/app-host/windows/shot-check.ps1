# Checks the window size request (std.app.35, ADR 1405) and AIL_APP_SHOT on the Windows host:
# one `view` line with "size":{"w":500,"h":300}, then the same with AIL_APP_SIZE=700x400 (which
# must win), then one with no size (1000x720). Each must write a PNG of the client area only, with no
# title bar or resize border (kksimp/ail#2237), so each PNG is the size asked for times the display scale.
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
# A point is `scale` pixels, and the PNG holds no frame: each side is the points asked for times the scale.
if (-not ($a[0] -lt $e[0] -and $e[0] -lt $n[0])) { Write-Output 'shot-check: RED widths do not grow 500 < 700 < 1000'; exit 1 }
$scale = $n[0] / 1000.0
foreach ($c in @(@($a, 500, 300), @($e, 700, 400), @($n, 1000, 720))) {
    if ([Math]::Abs($c[0][0] - $c[1] * $scale) -gt 2 -or [Math]::Abs($c[0][1] - $c[2] * $scale) -gt 2) {
        Write-Output "shot-check: RED $($c[0][0])x$($c[0][1]) pixels is not $($c[1])x$($c[2]) points at scale $scale (a frame in the shot?)"; exit 1
    }
}
Remove-Item -Recurse -Force $tmp
Write-Output 'shot-check: GREEN'
