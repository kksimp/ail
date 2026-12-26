# The FFI ABI check on Windows (ADR 1074; tools/ffi-abi/run.sh): builds abi.c
# as ailabi.dll with clang or gcc when one is installed, builds abi.ail with
# this checkout's compiler, runs it from the DLL's folder and compares with abi.out.
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
Set-Location $root
$tmp = Join-Path ([IO.Path]::GetTempPath()) ("ffi-abi-" + [Guid]::NewGuid())
New-Item -ItemType Directory $tmp | Out-Null
try {
    $cc = (Get-Command clang, gcc -ErrorAction SilentlyContinue | Select-Object -First 1)
    $prebuilt = Join-Path $PSScriptRoot 'prebuilt\ailabi.dll'
    if ($cc) {
        & $cc.Source -O2 -shared tools/ffi-abi/abi.c -o (Join-Path $tmp 'ailabi.dll')
        if ($LASTEXITCODE -ne 0) { throw 'the C library did not build' }
    } elseif (Test-Path $prebuilt) {
        # Built on another machine (tools/ffi-abi/package-win.sh).
        Copy-Item $prebuilt (Join-Path $tmp 'ailabi.dll')
    } else {
        Write-Output 'ffi-abi: SKIPPED (no clang or gcc, and no tools\ffi-abi\prebuilt\ailabi.dll: see tools/ffi-abi/package-win.sh)'
        exit 0
    }
    & powershell -NoProfile -ExecutionPolicy Bypass -File .\ail.ps1 build tools/ffi-abi/abi.ail -o (Join-Path $tmp 'abi.exe')
    if ($LASTEXITCODE -ne 0) { throw 'abi.ail did not build' }
    Push-Location $tmp
    $out = & .\abi.exe 2>&1 | Out-String
    Pop-Location
    # A call with arguments past the registers allocates nothing: AIL_GC_STATS writes a line at every collection.
    & powershell -NoProfile -ExecutionPolicy Bypass -File .\ail.ps1 build tools/ffi-abi/alloc.ail -o (Join-Path $tmp 'alloc.exe')
    if ($LASTEXITCODE -ne 0) { throw 'alloc.ail did not build' }
    Push-Location $tmp
    $env:AIL_GC_STATS = '1'
    $got = (& .\alloc.exe 2>&1 | Out-String).Trim()
    Remove-Item Env:AIL_GC_STATS
    Pop-Location
    if ($got -ne '2001297000000') { Write-Output $got; Write-Output 'ffi-abi: RED (alloc.ail collected, or gave a wrong sum)'; exit 1 }
    # C functions from several threads at once (ffi.load.4): a fault shows in some runs only, so five runs.
    & powershell -NoProfile -ExecutionPolicy Bypass -File .\ail.ps1 build tools/ffi-abi/threads.ail -o (Join-Path $tmp 'threads.exe')
    if ($LASTEXITCODE -ne 0) { throw 'threads.ail did not build' }
    $twant = (Get-Content -Raw tools/ffi-abi/threads.out).Replace("`r`n", "`n").Trim()
    Push-Location $tmp
    foreach ($i in 1..5) {
        $tgot = (& .\threads.exe 2>&1 | Out-String).Replace("`r`n", "`n").Trim()
        if ($LASTEXITCODE -ne 0 -or $tgot -ne $twant) { Pop-Location; Write-Output $tgot; Write-Output "ffi-abi: RED (threads.ail: exit $LASTEXITCODE)"; exit 1 }
    }
    Pop-Location
    $want = Get-Content -Raw tools/ffi-abi/abi.out
    if ($out.Replace("`r`n", "`n") -eq $want.Replace("`r`n", "`n")) { Write-Output 'ffi-abi: GREEN' }
    else { Write-Output $out; Write-Output 'ffi-abi: RED'; exit 1 }
} finally {
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
