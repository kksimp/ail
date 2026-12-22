# Job 1 for ail-win (kksimp/ail#2884): up to 30 builds (stops at the third failure) of compiler/main.ail by the published Windows seed at the issue's pin.
# powershell -File job1-win.ps1 -Repo C:\Users\kaleb\ail -Out C:\Users\kaleb\stress-2884    Pushes nothing.
param([string]$Repo, [string]$Out, [int]$Runs = 30)
$P = '7197243d605f0e867e6f2f9661a362f6be57635d'
New-Item -ItemType Directory -Force $Out | Out-Null
Set-Location $Repo; git fetch -q origin
$w = Join-Path $Out 'src'
if (-not (Test-Path $w)) { git worktree add -q --detach $w $P }
Set-Location $w; git log -1 --format=%H
Get-CimInstance Win32_Processor | Select-Object Name, NumberOfLogicalProcessors | Format-List
.\ail.ps1 help | Out-Null
$seed = Join-Path $w '.native\seed.exe'; (Get-FileHash $seed).Hash
$main = (Join-Path $w 'compiler\main.ail') -replace '\\', '/'
$ok = 0; $bad = 0; $shas = @{}
for ($i = 1; $i -le $Runs; $i++) {
    # Every second run on one worker, to tell a thread race from the rest.
    if ($i % 2 -eq 0) { $env:AIL_THREADS = '1' } else { Remove-Item Env:AIL_THREADS -ErrorAction SilentlyContinue }
    $log = Join-Path $Out "run$i.log"; $exe = Join-Path $Out "run$i.exe"
    & $seed build $main -o $exe 2> $log
    if ($LASTEXITCODE -eq 0) { $ok++; $h = (Get-FileHash $exe).Hash.Substring(0, 16); $shas[$h] = 1 + [int]$shas[$h]; Remove-Item $exe }
    else { $bad++; "run $i (workers '$($env:AIL_THREADS)') failed $LASTEXITCODE"; Get-Content $log -TotalCount 5; if ($bad -ge 3) { "stopped at the third failure, after $i runs"; break } }
}
"ok $ok, failed $bad"; $shas
