# Tests on Windows that two AIL checkouts can be used in one PowerShell session: each .\ail.ps1 builds its CLI with its own
# compiler folder, hands its own paths to what it starts, and leaves the caller's AIL variables as they were. It makes two
# small checkouts with a stand-in seed, so it builds no compiler and takes a few seconds.
#
#   powershell -ExecutionPolicy Bypass -File tools\gate\test-two-checkouts.ps1 [STANDIN.exe]
#
# STANDIN.exe is the program below, already built; without it this checkout's ail.ps1 builds it.
# Prints one RED line per failure; the last line is `TWO-CHECKOUTS GREEN` or `TWO-CHECKOUTS RED (N)`.
param([string]$Standin = '')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$script:fails = 0
function Is([string]$what, [string]$got, [string]$want) {
    if ($got -cne $want) { $script:fails += 1; Write-Output "RED two-checkouts: ${what}: got '$got', want '$want'" }
}
$t = Join-Path ([System.IO.Path]::GetTempPath()) ('ail-two-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $t | Out-Null
$names = 'AIL_ROOT', 'AIL_COMPILER', 'AIL', 'AIL_INSTRUMENT', 'AIL_NATIVE_FRESH'
$saved = @{}
foreach ($v in $names) { $saved[$v] = [Environment]::GetEnvironmentVariable($v) }
try {
    # As the seed (`build MAIN -o OUT`) it writes down what it was given and copies itself; as the CLI it prints its paths.
    $source = @'
use std.env
use std.fs

fn var(name str) str
    env.get(name) else "unset"

fn main() !
    args := env.args()
    root := var("AIL_ROOT")
    if args.len() == 4 and args[0] == "build"
        fs.write_text("{root}/.native/build-env", "{var("AIL_COMPILER")} {var("AIL_INSTRUMENT")}")?
        fs.write_bytes(args[3], fs.read_bytes("{root}/.native/seed.exe")?)?
    else
        print("{root} {var("AIL_COMPILER")} {var("AIL")} {var("AIL_INSTRUMENT")}")
'@
    if (-not $Standin) {
        [System.IO.File]::WriteAllText((Join-Path $t 'standin.ail'), ($source -replace "`r`n", "`n") + "`n")
        $Standin = Join-Path $t 'standin.exe'
        & (Join-Path $root 'ail.ps1') build (Join-Path $t 'standin.ail') -o $Standin
        if ($LASTEXITCODE -ne 0) { Write-Output 'RED two-checkouts: the stand-in seed did not build'; exit 1 }
    }
    foreach ($name in 'one', 'two') {
        $d = Join-Path $t $name
        foreach ($sub in 'compiler', 'std', '.native', 'tools\release') { New-Item -ItemType Directory -Force -Path (Join-Path $d $sub) | Out-Null }
        Copy-Item (Join-Path $root 'ail.ps1') $d
        Copy-Item $Standin (Join-Path $d '.native\seed.exe')
        Set-Content -Encoding ascii (Join-Path $d 'compiler\main.ail') $name
        Set-Content -Encoding ascii (Join-Path $d 'tools\release\SEED_TAG') 'standin'
        Set-Content -Encoding ascii (Join-Path $d '.native\seed.tag') 'standin'
    }
    # `none`: the variable is not set at all. The second round has values the caller set for something else.
    foreach ($caller in 'none', 'C:/elsewhere') {
        foreach ($v in $names) { Remove-Item "Env:$v" -ErrorAction SilentlyContinue }
        $kept = ''
        if ($caller -ne 'none') {
            $env:AIL_ROOT = $caller; $env:AIL_COMPILER = "$caller/compiler"; $env:AIL = "$caller/ail.cmd"; $env:AIL_INSTRUMENT = 'trace'
            $kept = "$caller $caller/compiler $caller/ail.cmd trace"
        }
        $instrument = if ($caller -eq 'none') { 'unset' } else { 'trace' }
        foreach ($name in 'one', 'two', 'one') {
            $d = Join-Path $t $name
            $own = $d -replace '\\', '/'
            Remove-Item -Force (Join-Path $d '.native\ail.exe'), (Join-Path $d '.native\build-env') -ErrorAction SilentlyContinue
            $said = & (Join-Path $d 'ail.ps1') fmt x
            Is "checkout $name, caller $caller, exit status" "$LASTEXITCODE" '0'
            Is "checkout $name, caller $caller, the build" "$(Get-Content (Join-Path $d '.native\build-env') -ErrorAction SilentlyContinue)" "$own/compiler unset"
            Is "checkout $name, caller $caller, the CLI" "$said" "$own $own/compiler $own/ail.cmd $instrument"
            Is "checkout $name, caller $caller, left behind" "$env:AIL_ROOT $env:AIL_COMPILER $env:AIL $env:AIL_INSTRUMENT".Trim() $kept
        }
    }
} finally {
    foreach ($v in $names) { if ($null -eq $saved[$v]) { Remove-Item "Env:$v" -ErrorAction SilentlyContinue } else { Set-Item "Env:$v" $saved[$v] } }
    Remove-Item -Recurse -Force $t -ErrorAction SilentlyContinue
}
if ($script:fails -eq 0) { Write-Output 'TWO-CHECKOUTS GREEN' } else { Write-Output "TWO-CHECKOUTS RED ($($script:fails))" }
exit $script:fails
