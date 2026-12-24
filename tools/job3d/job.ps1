# Checks std.gfx3d on Windows with a GPU (ADR 1692). From the repository root:
#   powershell -ExecutionPolicy Bypass -File tools\job3d\job.ps1
# Runs the scene case, the Vulkan picture against the CPU's, and the demo by the direct window
# and by copied frames, checking each window's pixels and frame counts. Each route then runs
# 20 seconds at 1920x1080 and prints its frame times. It needs a signed-in, unlocked desktop.
$ErrorActionPreference = 'Continue'
Set-Location (Join-Path $PSScriptRoot '..\..')
$script:fail = 0
function Bad($why) { Write-Output "FAILED: $why"; $script:fail = 1 }
$out = Join-Path $env:TEMP 'gfx3d-job'
New-Item -ItemType Directory -Force $out | Out-Null

Write-Output '== case'
$got = & .\ail.ps1 run tests\cases\std_gfx3d_scene.ail 2>&1 | Out-String
$want = Get-Content tests\cases\std_gfx3d_scene.out -Raw
if (($got -replace "`r", '').Trim() -ne ($want -replace "`r", '').Trim()) { Bad "the scene case"; Write-Output $got }
Write-Output '== Vulkan'
# A line that ends in `false` is a check that failed, whatever the program returns.
$said = & .\ail.ps1 run tools\job3d\gpu.ail 2>&1
$code = $LASTEXITCODE
$said
if ($code -ne 0) { Bad 'gpu.ail' }
$wrong = @($said | Where-Object { "$_" -match 'false\s*$' }).Count
if ($wrong -ne 0) { Bad "gpu.ail has $wrong lines that end in false" }
Write-Output '== app host'
& .\tools\app-host\windows\run.ps1
if ($LASTEXITCODE -ne 0) { Bad 'the app host build' }
& .\ail.ps1 build tools\job3d\demo.ail -o "$out\demo.exe"
if ($LASTEXITCODE -ne 0) { Bad 'the demo build' }

Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Win {
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int L, T, R, B; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out Rect r);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
'@
[Win]::SetProcessDPIAware() | Out-Null
$env:AIL_ROOT = (Get-Location).Path
foreach ($route in 'direct', 'copy') {
    Write-Output "== route $route"
    $env:AIL_3D_PRESENT = $route
    $demo = Start-Process "$out\demo.exe" -PassThru -NoNewWindow -RedirectStandardError "$out\$route.err" -RedirectStandardOutput "$out\$route.log"
    Start-Sleep 6
    $shown = Get-Process | Where-Object { $_.MainWindowTitle -eq 'AIL 3D' } | Select-Object -First 1
    if ($shown) {
        [Win]::SetForegroundWindow($shown.MainWindowHandle) | Out-Null
        Start-Sleep 1
        $r = New-Object Win+Rect
        [Win]::GetWindowRect($shown.MainWindowHandle, [ref]$r) | Out-Null
        $img = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
        $g = [System.Drawing.Graphics]::FromImage($img)
        $g.CopyFromScreen($r.L, $r.T, 0, 0, $img.Size)
        $img.Save("$out\$route.png", [System.Drawing.Imaging.ImageFormat]::Png)
        $g.Dispose(); $img.Dispose()
        & .\ail.ps1 run tools\job3d\shot.ail "$out\$route.png"
        if ($LASTEXITCODE -ne 0) { Bad "route ${route}: the window shows no map (is the screen unlocked?)" }
    } else { Bad "route ${route}: no window" }
    Start-Sleep 5
    Stop-Process -Id $demo.Id -Force -ErrorAction SilentlyContinue
    Start-Sleep 1
    $lines = Get-Content "$out\$route.err" -ErrorAction SilentlyContinue
    $lines | Select-Object -First 20
    $counts = $lines | Where-Object { $_ -match 'frames shared,' } | Select-Object -Last 1
    $good = if ($route -eq 'direct') { $counts -match '^[1-9]\d* frames shared, 0 copied$' } else { $counts -match '^0 frames shared, [1-9]\d* copied$' }
    if (-not $good) { Bad "route ${route}: $counts" }
}
foreach ($route in 'direct', 'copy') {
    Write-Output "== 1920x1080, route $route"
    $env:AIL_3D_PRESENT = $route
    $env:AIL_DEMO_SIZE = '1920x1080'
    $demo = Start-Process "$out\demo.exe" -PassThru -NoNewWindow -RedirectStandardError "$out\big-$route.err" -RedirectStandardOutput "$out\big-$route.log"
    Start-Sleep 20
    Stop-Process -Id $demo.Id -Force -ErrorAction SilentlyContinue
    Start-Sleep 1
    $env:AIL_DEMO_SIZE = $null
    $lines = Get-Content "$out\big-$route.err" -ErrorAction SilentlyContinue
    $times = $lines | Where-Object { $_ -match '^frame times:' } | Select-Object -Last 1
    Write-Output ($lines | Where-Object { $_ -match 'frames shared,' } | Select-Object -Last 1)
    if ($times) { Write-Output $times } else { Bad "route ${route} at 1920x1080: no frame times"; $lines | Select-Object -First 20 }
}
# The same with 10 ms of program work a frame: the direct route draws alongside it (std.gfx3d.64).
Write-Output '== 1920x1080, route direct, 10 ms of program work'
$env:AIL_3D_PRESENT = 'direct'
$env:AIL_DEMO_SIZE = '1920x1080'
$env:AIL_DEMO_BUSY = '10'
$demo = Start-Process "$out\demo.exe" -PassThru -NoNewWindow -RedirectStandardError "$out\busy.err" -RedirectStandardOutput "$out\busy.log"
Start-Sleep 20
Stop-Process -Id $demo.Id -Force -ErrorAction SilentlyContinue
Start-Sleep 1
$env:AIL_DEMO_SIZE = $null
$env:AIL_DEMO_BUSY = $null
$lines = Get-Content "$out\busy.err" -ErrorAction SilentlyContinue
$times = $lines | Where-Object { $_ -match '^frame times:' } | Select-Object -Last 1
if ($times) { Write-Output $times } else { Bad 'the busy run: no frame times'; $lines | Select-Object -First 20 }
# std.gfx3d.10: the direct window stays while the tree around its canvas changes shape.
Write-Output '== layout changes, route direct'
& .\ail.ps1 build tools\job3d\rebuild.ail -o "$out\rebuild.exe"
$env:AIL_3D_PRESENT = 'direct'
$demo = Start-Process "$out\rebuild.exe" -PassThru -NoNewWindow -RedirectStandardError "$out\rebuild.err" -RedirectStandardOutput "$out\rebuild.log"
Start-Sleep 12
Stop-Process -Id $demo.Id -Force -ErrorAction SilentlyContinue
Start-Sleep 1
$last = Get-Content "$out\rebuild.err" -ErrorAction SilentlyContinue | Where-Object { $_ -match '^rebuild step' } | Select-Object -Last 1
Write-Output $last
if (-not ($last -match 'step (\d+): [1-9]\d* shared, 0 copied' -and [int]$Matches[1] -ge 200)) { Bad 'the view did not stay through layout changes' }
if ($script:fail) { Write-Output 'GFX3D FAILED' } else { Write-Output 'GFX3D OK' }
exit $script:fail
