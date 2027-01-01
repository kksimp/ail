# Download the native compiler seed for this host, from seeds.voltare.us first and then the repository's release, and install it
# as .native\seed(.exe) (ADR 0855), the PowerShell twin of fetch-seed.sh. The SHA-256 in
# tools\release\seeds.sha256 must match; nothing unverified is installed. Tries the plain release-download URL
# first (no login); if that fails, as it does while the repository is private, falls back to `gh` or GITHUB_TOKEN.
#   tools\release\fetch-seed.ps1 [TAG]     TAG defaults to the first line of tools\release\SEED_TAG
param([string]$Tag = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$onWindows = -not ($IsLinux -or $IsMacOS)
$arch = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
# Not Get-FileHash: Windows PowerShell 5.1 started from inside PowerShell 7 inherits its module path and can't load that command.
function Sha256([string]$path) {
    $in = [System.IO.File]::OpenRead($path)
    try { ([BitConverter]::ToString([System.Security.Cryptography.SHA256]::Create().ComputeHash($in)) -replace '-', '').ToLower() } finally { $in.Dispose() }
}
# curl (part of Windows since 10) stops a download that gets no byte for 60 s and goes on from there; three tries in all.
# Invoke-WebRequest, used without curl, can only limit the whole download.
function Get-Url([string]$uri, [string]$out, [string[]]$options = @()) {
    $curl = Get-Command -CommandType Application curl.exe, curl -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $curl) {
        $h = @{}
        for ($i = 1; $i -lt $options.Count; $i += 2) { $name, $value = $options[$i] -split ': ', 2; $h[$name] = $value }
        Invoke-WebRequest -UseBasicParsing -TimeoutSec 900 -Headers $h -Uri $uri -OutFile $out
        return
    }
    for ($i = 1; $i -le 3; $i++) {
        & $curl.Source -fsSL --connect-timeout 20 --speed-limit 1 --speed-time 60 -C - @options -o $out $uri
        $rc = $LASTEXITCODE
        if ($rc -eq 0) { return }
        if ($rc -eq 33) { Remove-Item -Force $out -ErrorAction SilentlyContinue }
        # 22: the server answered with an error, and asking again gives the same.
        if ($rc -eq 22 -or $i -eq 3) { throw "curl status $rc for $uri" }
        Write-Host "fetch-seed: download stopped (curl status $rc, try $i of 3); trying again"
    }
}
function Fail([string]$m) { [Console]::Error.WriteLine("fetch-seed: $m"); exit 2 }
if ($onWindows -and $arch -eq 'X64') { $asset = 'ail-seed-x86_64-windows.exe' }
elseif ($IsLinux -and $arch -eq 'X64') { $asset = 'ail-seed-x86_64-linux' }
elseif ($IsLinux -and $arch -eq 'Arm64') { $asset = 'ail-seed-aarch64-linux' }
elseif ($IsMacOS -and $arch -eq 'Arm64') { $asset = 'ail-seed-aarch64-macos' }
else { Fail "unsupported host $arch" }
if (-not $Tag) { $Tag = (Get-Content (Join-Path $PSScriptRoot 'SEED_TAG') -TotalCount 1 -ErrorAction SilentlyContinue) }
$line = Get-Content (Join-Path $PSScriptRoot 'seeds.sha256') -ErrorAction SilentlyContinue | Where-Object { ($_ -split '\s+')[1] -eq $asset }
if (-not $Tag -or -not $line) { Fail "no seed is published yet for $asset (tools\release\seeds.sha256)" }
$want = ($line -split '\s+')[0].ToLower()
$repo = 'kksimp/ail'
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("ail-seed-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $tmp | Out-Null
$file = Join-Path $tmp $asset
try {
    $plain = $false
    [Console]::Error.WriteLine("fetch-seed: downloading $asset ($Tag)")
    $mirror = if ($env:AIL_SEED_HOST -ne $null) { $env:AIL_SEED_HOST } else { 'https://seeds.voltare.us' }
    # Windows can't hold an empty variable, so `none` turns the mirror off on every host (ADR 1210).
    if ($mirror -eq 'none') { $mirror = '' }
    if ($mirror) {
        try {
            $ProgressPreference = 'SilentlyContinue'
            [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
            Get-Url "$mirror/ail/$Tag/$asset" $file
            # A mirror copy that fails the pinned hash is discarded and the release is tried.
            if ((Sha256 $file) -eq $want) { $plain = $true } else {
                Remove-Item -Force $file
                # Usually a TAG other than this checkout's pin (tools\release\SEED_TAG): seeds.sha256 holds the pin's hashes only.
                Write-Host "fetch-seed: $mirror/ail/$Tag/$asset doesn't match the hash in tools\release\seeds.sha256 (is $Tag this checkout's pin?); trying the release"
            }
        } catch { Remove-Item -Force $file -ErrorAction SilentlyContinue }
    }
    if (-not $plain) { try {
        # TLS 1.2 for Windows PowerShell 5.1, whose default may be older; no progress bar, which slows 5.1 down.
        $ProgressPreference = 'SilentlyContinue'
        [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
        Get-Url "https://github.com/$repo/releases/download/$Tag/$asset" $file
        $plain = $true
    } catch { Remove-Item -Force $file -ErrorAction SilentlyContinue } }
    $gh = $null
    if (-not $plain) { $gh = Get-Command gh -ErrorAction SilentlyContinue }
    # Under 'Stop', 5.1 turns a redirected error line of `gh` (not signed in) into an exception.
    if ($gh) { $ErrorActionPreference = 'Continue'; & gh auth status *> $null; $ErrorActionPreference = 'Stop' }
    if ($plain) {
        # Downloaded without a login; the SHA-256 check below still applies.
    } elseif ($gh -and $LASTEXITCODE -eq 0) {
        $id = & gh api "repos/$repo/releases/tags/$Tag" --jq ".assets[] | select(.name == \`"$asset\`") | .id"
        if (-not $id) { Fail "release $Tag has no asset $asset" }
        # `gh release download`, not `gh api ... > $file`: Windows PowerShell 5.1 would re-encode a redirected native
        # stream as text, and the seed would not match its SHA-256.
        & gh release download $Tag --repo $repo --pattern $asset --output $file --clobber
        if ($LASTEXITCODE -ne 0) { Fail "can't download $asset from release $Tag" }
    } elseif ($env:GITHUB_TOKEN) {
        $h = @{ Authorization = "Bearer $env:GITHUB_TOKEN" }
        $rel = Invoke-RestMethod -Headers $h -Uri "https://api.github.com/repos/$repo/releases/tags/$Tag"
        $id = ($rel.assets | Where-Object { $_.name -eq $asset } | Select-Object -First 1).id
        if (-not $id) { Fail "release $Tag has no asset $asset" }
        Remove-Item -Force $file -ErrorAction SilentlyContinue
        Get-Url "https://api.github.com/repos/$repo/releases/assets/$id" $file @('-H', "Authorization: Bearer $env:GITHUB_TOKEN", '-H', 'Accept: application/octet-stream')
    } else {
        Fail "can't download $asset from release $Tag (for a private copy, sign in with gh or set GITHUB_TOKEN)"
    }
    $got = (Sha256 $file)
    if ($got -ne $want) { Fail "SHA-256 mismatch for $asset (got $got, want $want); not installing" }
    $dest = Join-Path $root '.native'
    New-Item -ItemType Directory -Force -Path $dest | Out-Null
    $seed = Join-Path $dest $(if ($onWindows) { 'seed.exe' } else { 'seed' })
    Copy-Item -Force $file $seed
    if (-not $onWindows) { & chmod +x $seed }
    [Console]::Error.WriteLine("fetch-seed: installed $asset ($Tag) as $seed")
} finally {
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
# Success is exit 0 for every caller: the plain download runs no native command, so $LASTEXITCODE would be unset.
exit 0
