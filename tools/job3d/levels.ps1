# Times the quality levels of std.gfx3d on this machine, 5 to 15 minutes, with
# nothing on the screen. From the repository root:
#   powershell -ExecutionPolicy Bypass -File tools\job3d\levels.ps1 [WIDTH HEIGHT] [low | medium | high | ultra]... [quick]
# 1920 by 1080 unless said. Close games and videos first, and plug a laptop in.
# Ends with the folder to send: a text file and a picture of each level.
param(
    [int]$Width = 1920,
    [int]$Height = 1080,
    [Parameter(ValueFromRemainingArguments = $true)]
    [ValidateSet('low', 'medium', 'high', 'ultra', 'quick')]
    [string[]]$Words = @()
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..\..')
$out = if ($env:AIL_LEVELS_OUT) { $env:AIL_LEVELS_OUT } else { Join-Path $env:TEMP "ail-levels-${Width}x${Height}" }
New-Item -ItemType Directory -Force $out | Out-Null
$exe = Join-Path $out 'levels.exe'
& .\ail.ps1 build tools\job3d\levels.ail -o $exe
if ($LASTEXITCODE -ne 0) { throw 'the build failed' }
& $exe $Width $Height @Words $out
if ($LASTEXITCODE -ne 0) { throw 'the run failed' }
Remove-Item $exe
Write-Output "Send this folder: $out"
