# Checks that the Windows host sizes a std.gfx window to its surface (std.gfx.6): a canvas that is the
# whole view and a 400x300 surface must give a client area of 416x316 points. It reads the size from
# AIL_APP_SHOT, so it needs no `vsync` and so no visible desktop.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\gfx-size-check.ps1
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here 'build\AILAppHost.exe'
if (-not (Test-Path $exe)) { Write-Output 'gfx-size-check: build the host first (run.ps1)'; exit 2 }
Add-Type -AssemblyName System.Core, System.Drawing
$w = 400; $h = 300; $stride = $w * 4; $guard = 16384
$name = "Local\ail-gfx-size-$PID"
$mmf = [System.IO.MemoryMappedFiles.MemoryMappedFile]::CreateNew($name, $guard + $stride * $h * 2 + $guard)
$png = Join-Path $env:TEMP "ail-gfx-size-$PID.png"

$psi = New-Object System.Diagnostics.ProcessStartInfo $exe
$psi.UseShellExecute = $false
$psi.RedirectStandardInput = $true
$psi.RedirectStandardOutput = $true
$psi.EnvironmentVariables['AIL_APP_SHOT'] = $png
$psi.EnvironmentVariables['AIL_APP_SHOT_EXIT'] = '1'
$psi.EnvironmentVariables.Remove('AIL_APP_SIZE')
$p = [System.Diagnostics.Process]::Start($psi)
$drain = $p.StandardOutput.ReadToEndAsync()
$p.StandardInput.WriteLine("{`"v`":1,`"t`":`"view`",`"title`":`"size`",`"focus`":`"`",`"tree`":{`"kind`":`"Canvas`",`"id`":`"gfx`",`"w`":$w,`"h`":$h,`"ops`":[]}}")
$p.StandardInput.WriteLine("{`"v`":1,`"t`":`"surface`",`"id`":`"gfx`",`"w`":$w,`"h`":$h,`"stride`":$stride,`"offset`":$guard,`"count`":2,`"name`":`"$($name.Replace('\', '\\'))`"}")
$p.StandardInput.Flush()
if (-not $p.WaitForExit(15000)) { $p.Kill(); Write-Output 'gfx-size-check: RED the host did not exit'; exit 1 }
if (-not (Test-Path $png)) { Write-Output 'gfx-size-check: RED no PNG'; exit 1 }
$img = [System.Drawing.Image]::FromFile($png)
$pw = $img.Width; $ph = $img.Height
$img.Dispose(); $mmf.Dispose(); Remove-Item $png
# The PNG is in pixels: points times the display scale.
$scale = $pw / ($w + 16.0)
Write-Output "gfx-size-check: ${pw}x${ph} pixels"
if ($scale -lt 0.99 -or $scale -gt 4 -or [Math]::Abs($ph - ($h + 16) * $scale) -gt 2) {
    Write-Output 'gfx-size-check: RED the window does not fit the surface'; exit 1
}
Write-Output 'gfx-size-check: GREEN'
