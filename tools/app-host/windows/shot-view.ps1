# Draws one `view` line (a JSON file, e.g. tests\ui\spacing_clip_view.json) in the Windows host and
# writes the window to a PNG (AIL_APP_SHOT, kksimp/ail#1752). Build the host first (run.ps1).
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\shot-view.ps1 VIEW.json OUT.png [WxH]
param([string]$View, [string]$Out, [string]$Size = '400x240')
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here 'build\AILAppHost.exe'
if (-not $View -or -not $Out) { Write-Output 'usage: shot-view.ps1 VIEW.json OUT.png [WxH]'; exit 2 }
if (-not (Test-Path $exe)) { Write-Output 'shot-view: build the host first (run.ps1)'; exit 2 }
if (Test-Path $Out) { Remove-Item $Out }
$psi = New-Object System.Diagnostics.ProcessStartInfo $exe
$psi.UseShellExecute = $false
$psi.RedirectStandardInput = $true
$psi.EnvironmentVariables['AIL_APP_SIZE'] = $Size
$psi.EnvironmentVariables['AIL_APP_SHOT'] = (Resolve-Path (Split-Path -Parent $Out)).Path + '\' + (Split-Path -Leaf $Out)
$psi.EnvironmentVariables['AIL_APP_SHOT_EXIT'] = '1'
$p = [System.Diagnostics.Process]::Start($psi)
$p.StandardInput.WriteLine((Get-Content -Raw -Encoding UTF8 $View).Trim()); $p.StandardInput.Flush()
if (-not $p.WaitForExit(20000)) { $p.Kill(); Write-Output 'shot-view: the host did not exit'; exit 1 }
if (Test-Path $Out) { Write-Output "shot-view: wrote $Out" } else { Write-Output 'shot-view: no PNG'; exit 1 }
