# The FFI ABI check as built on another machine (tools/ffi-abi/package-win.sh): run it from its own folder, on a
# Windows with no C compiler and no checkout.
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$want = (Get-Content -Raw abi.out).Replace("`r`n", "`n").TrimEnd()
$out = (& .\abi.exe 2>&1 | Out-String).Replace("`r`n", "`n").TrimEnd()
$rc = $LASTEXITCODE
$env:AIL_GC_STATS = '1'
$got = (& .\alloc.exe 2>&1 | Out-String).Trim()
Remove-Item Env:AIL_GC_STATS
if ($rc -eq 0 -and $out -eq $want -and $got -eq '2001297000000') { Write-Output 'ffi-abi: GREEN' }
else { Write-Output $out; Write-Output "exit $rc"; Write-Output $got; Write-Output 'ffi-abi: RED'; exit 1 }
