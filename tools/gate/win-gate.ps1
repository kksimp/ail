# The native gate on Windows in one command, printing only what failed (the PowerShell twin of mac-gate.sh, ADR 0842).
#   tools\gate\win-gate.ps1            from the repository root, on the branch under test (or: .\ail.ps1 selftest)
# Runs gate.ail's suites, which build and run everything with the native compiler, and prints one line per failing
# suite plus the first lines of its message. Silence means green: the last line is `GATE GREEN` or `GATE RED (N failures)`.
# Full logs stay in $env:TEMP\ail-gate\*.log. The suites are tools\gate\suites.txt, the list mac-gate.sh runs: this gate
# gates a release like the other two (ADR 0925). The suites need sh, perl and friends from Git for Windows.
$ErrorActionPreference = 'Continue'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Set-Location $root
# A std.app program would open the host's window and wait for ever: a host path that doesn't exist makes `app.run` fail at once.
if (-not $env:AIL_APP_HOST) { $env:AIL_APP_HOST = 'C:/nonexistent/ail-app-host' }
# The suites run `sh`, `perl`, `rm` and friends: Git for Windows has them in usr\bin. Put Git's bin and usr\bin FIRST on PATH, or
# stop here: later on PATH, `bash` can be WSL's (the WindowsApps alias or System32\bash.exe), whose `./ail` reports linux,
# fetches the Linux seed and leaves a Linux ELF in .native\ail for the next suite.
$gitDirs = @('Git\usr\bin', 'Git\bin') | ForEach-Object { Join-Path $env:ProgramFiles $_ } | Where-Object { Test-Path $_ }
if ($gitDirs) {
    $rest = ($env:PATH -split ';') | Where-Object { $_ -and ($gitDirs -notcontains $_.TrimEnd('\')) }
    $env:PATH = (@($gitDirs) + @($rest)) -join ';'
}
$missing = @('sh', 'perl', 'rm', 'mktemp') | Where-Object { -not (Get-Command $_ -ErrorAction SilentlyContinue) }
if ($missing) { "GATE RED (missing tools on PATH: $($missing -join ' '); install Git for Windows or add its usr\bin)"; exit 1 }
# gate.ail builds into $TMPDIR (default /tmp) and Git's perl and sh start the programs from there: with TMPDIR unset, /tmp means
# a different directory to the native build and to Git's tools, and every example "ran" with no output. A Windows path with `/` is the same to both.
if (-not $env:TMPDIR) { $env:TMPDIR = $env:TEMP -replace '\\', '/' }
$out = Join-Path $env:TEMP 'ail-gate'
New-Item -ItemType Directory -Force -Path $out | Out-Null
# Logs of an earlier run would be counted again by the shard check below (three earlier runs left 12 of 4 shards, ran 900 of 300): start from an empty log directory.
Get-ChildItem $out -Filter 'gate_*' -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
$ail = Join-Path $root 'ail.ps1'
$fails = 0
$pattern = '^RED |^test .* FAILED|panicked at|differs from|^error|disagreement|FAIL '

# Read a log that a process may still hold open: the suite's own process has ended, but a child it started can keep
# its inherited stderr handle a moment longer, and File.ReadAllText then fails with a sharing violation (chain123
# spec on Evas-PC, 2026-12-07). Opened for reading with FileShare.ReadWrite, tried again for a few seconds.
function Read-SharedText([string]$path) {
    for ($i = 0; $i -lt 20; $i++) {
        try {
            $fs = [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]'ReadWrite, Delete')
            try { return (New-Object IO.StreamReader($fs)).ReadToEnd() } finally { $fs.Dispose() }
        } catch [IO.IOException] { Start-Sleep -Milliseconds 250 }
    }
    "RED gate: could not read $path (held open by another process)`n"
}

# A log's lines, read through Read-SharedText (Select-String -Path, Get-Content and File.ReadAllText all open the file
# without sharing a writer, and a suite's child process can still hold its gate_NAME.log: chain129 spec, 2026-12-07).
function Get-LogLines([string]$path) {
    if (-not (Test-Path $path)) { return @() }
    @((Read-SharedText $path) -split "`r?`n")
}

# Append to a log that a process may still hold open, with the same sharing and retries. 1 when it was written.
function Add-SharedText([string]$path, [string]$text) {
    for ($i = 0; $i -lt 20; $i++) {
        try {
            $fs = [IO.File]::Open($path, [IO.FileMode]::Append, [IO.FileAccess]::Write, [IO.FileShare]'ReadWrite, Delete')
            try { $w = New-Object IO.StreamWriter($fs); $w.Write($text); $w.Flush(); return 1 } finally { $fs.Dispose() }
        } catch [IO.IOException] { Start-Sleep -Milliseconds 250 }
    }
    0
}

function Run([string]$name, [string[]]$cmdArgs) {
    $log = Join-Path $out "$name.log"
    & powershell -NoProfile -ExecutionPolicy Bypass -File $ail @cmdArgs *> $log
    # The gate prints `RED name` lines for what failed: a log with one is red whatever the exit status says.
    $rc = $LASTEXITCODE
    $lines = Get-LogLines $log
    $redLines = @($lines | Where-Object { $_ -match '^RED ' })
    if ($rc -eq 0 -and $redLines.Count -eq 0) { return }
    $script:fails++
    "RED $name"
    $lines | Where-Object { $_ -match $pattern } | Select-Object -First 8 | ForEach-Object { $_.Substring(0, [Math]::Min(200, $_.Length)) }
}

# Every native binary must start.
$hello = Join-Path $out 'hello.exe'
& powershell -NoProfile -ExecutionPolicy Bypass -File $ail build tests/native/run/arith.ail -o $hello *> $null
if ($LASTEXITCODE -ne 0) { $fails++; 'RED native build of arith.ail' }
else {
    & $hello *> $null
    if ($LASTEXITCODE -ne 0) { $fails++; 'RED native binaries do not start' }
}
# Two checkouts in one PowerShell session: each uses its own compiler folder (a stand-in seed, a few seconds).
$two = Join-Path $out 'two-checkouts.log'
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'test-two-checkouts.ps1') *> $two
if ($LASTEXITCODE -ne 0) { $fails++; 'RED two-checkouts'; Get-LogLines $two | Select-Object -Last 12 }
# The build above made .native\ail.exe if it was missing or older than the compiler sources. Nothing in the gate edits
# those sources, so the thousands of `ail` calls the suites make skip that scan of compiler\ and std\ (ail.ps1).
$env:AIL_NATIVE_FRESH = '1'
# fix.auto.3 (ADR 1130): the suites check programs that are wrong on purpose, so no command writes a certain fix into them.
$env:AIL_FIX = '0'
$env:AIL_CHECK_TESTS = '0'
# Self-host stage 1: the native compiler must build from compiler/main.ail. .native\ail.exe is that very build (the seed
# made it), so nativex reuses it (NATIVE_COMPILER) and there is no extra 25-minute build here.
$native = Join-Path $root '.native\ail.exe'
if (Test-Path $native) {
    # Forward slashes: gate.ail hands this path to `sh -c`, which eats backslashes.
    $env:NATIVE_COMPILER = $native -replace '\\', '/'
} else {
    Run 'selfhost1' @('build', 'compiler/main.ail', '-o', (Join-Path $out 'native-compiler.exe'))
    $env:NATIVE_COMPILER = (Join-Path $out 'native-compiler.exe') -replace '\\', '/'
}
# The program suites (tools\gate\suites.txt), GATE_JOBS at a time (default: one per core, at most 4; GATE_JOBS=1 is one after another). Each suite
# is its own gate.ail run with its own TMPDIR and log (gate_NAME.log), so no two share a scratch tree. The first suite
# runs alone, so gate.ail is built once and the rest start from the build cache. nativex starts one process per core
# itself, so it runs alone after the others. times.log has the seconds each suite took, slowest first.
$suites = @(Get-Content (Join-Path $PSScriptRoot 'suites.txt') | ForEach-Object { $_.Trim() } | Where-Object { $_ -and -not $_.StartsWith('#') })
# A suite list passed as one quoted argument ("cases spec") is split: a space in a suite name would put spaces in its TMPDIR.
if ($args.Count -gt 0) { $suites = @($args | ForEach-Object { "$_" -split '\s+' } | Where-Object { $_ -ne '' }) }
$jobs = if ("$env:GATE_JOBS" -match '^[1-9]\d*$') { [int]$env:GATE_JOBS } else { [Math]::Min($(if ("$env:GATE_JOBS_MAX" -match '^[1-9]\d*$') { [int]$env:GATE_JOBS_MAX } else { 4 }), [Math]::Max(1, [int]$env:NUMBER_OF_PROCESSORS)) }
# One suite per 2 GB of RAM at most (ail-win has 5 GB and hung under 3-4 at once on 2026-11-29; issue #1711). An explicit GATE_JOBS wins.
if ("$env:GATE_JOBS" -notmatch '^[1-9]\d*$') {
    $ramGb = try { [int]((Get-CimInstance Win32_ComputerSystem -ErrorAction Stop).TotalPhysicalMemory / 1GB) } catch { 0 }
    if ($ramGb -gt 0) { $jobs = [Math]::Max(1, [Math]::Min($jobs, [int][Math]::Floor($ramGb / 2))) }
}
$tmpBase = $env:TMPDIR.TrimEnd('/')
$times = @()

function Start-Suite([string]$name) {
    # `cases@1/4` is shard 1 of 4 of a suite (tools\gate\suites.txt): its files are named cases_1_4.
    $tag = $name -replace '[@/]', '_'
    $tmp = "$tmpBase/gate-$tag"
    if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue }
    New-Item -ItemType Directory -Force -Path $tmp | Out-Null
    $log = Join-Path $out "gate_$tag.log"
    # The child takes the environment as it is now: its own TMPDIR, then ours back.
    $env:TMPDIR = $tmp
    # AIL_FAST_RUN=1 (`./ail`, under Git's sh): a plain `ail run FILE` skips the PowerShell start (about a second each, and the
    # cases and spec suites make thousands). `examples`, `cli`, `build_cache` and `docs` keep the full ail.ps1 path, so it
    # stays gated here; GATE_FAST_RUN=0 turns the fast path off for every suite.
    if ($env:GATE_FAST_RUN -ne '0' -and $name -notin 'examples', 'cli', 'build_cache', 'docs') { $env:AIL_FAST_RUN = '1' } else { Remove-Item Env:AIL_FAST_RUN -ErrorAction SilentlyContinue }
    $p = Start-Process -FilePath powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$ail`" run tools/gate/gate.ail $name" -WorkingDirectory $root -NoNewWindow -PassThru -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle   # without this, ExitCode can read empty after the process ends
    $env:TMPDIR = $tmpBase
    Remove-Item Env:AIL_FAST_RUN -ErrorAction SilentlyContinue
    @{ Name = $name; Proc = $p; Log = $log; Tmp = $tmp; Start = Get-Date }
}

function Finish-Suite($r) {
    $r.Proc.WaitForExit()
    $rc = $r.Proc.ExitCode
    $script:times += [pscustomobject]@{ Suite = $r.Name; Seconds = [int]((Get-Date) - $r.Start).TotalSeconds }
    # Every read and write of the suite's logs goes through the sharing helpers: a child can still hold them.
    $lines = Get-LogLines $r.Log
    if (Test-Path "$($r.Log).err") {
        $errText = Read-SharedText "$($r.Log).err"
        $lines += @($errText -split "`r?`n")
        # Kept beside the log when the log can't be written yet, so nothing is lost.
        if (Add-SharedText $r.Log $errText) { Remove-Item -Force "$($r.Log).err" -ErrorAction SilentlyContinue }
    }
    Remove-Item -Recurse -Force $r.Tmp -ErrorAction SilentlyContinue
    # The gate prints `RED name` lines for what failed: a log with one is red whatever the exit status says.
    $redLines = @($lines | Where-Object { $_ -match '^RED ' })
    $lines | Where-Object { $_ -match '^SKIPPED ' }
    if ($rc -eq 0 -and $redLines.Count -eq 0) { return }
    $script:fails++
    "RED $($r.Name)"
    # A suite that ended without a word (#2748): the exit status is all there is to tell a crash from a start-up failure.
    if (-not (@($lines) -match '\S')) { '  no output; exit status 0x{0:X8} after {1} s' -f $rc, $script:times[-1].Seconds }
    # Every failing case of the suite in one pass (GATE_SHOW lines, default 60), so one round fixes them all.
    $show = if ("$env:GATE_SHOW" -match '^[1-9]\d*$') { [int]$env:GATE_SHOW } else { 60 }
    $lines | Where-Object { $_ -match $pattern } | Select-Object -First $show | ForEach-Object { $_.Substring(0, [Math]::Min(200, $_.Length)) }
}

function Run-Pool([string[]]$names, [int]$width) {
    $queue = New-Object System.Collections.Queue
    foreach ($n in $names) { $queue.Enqueue($n) }
    $limit = 1
    $running = @()
    while ($queue.Count -gt 0 -or $running.Count -gt 0) {
        while ($queue.Count -gt 0 -and $running.Count -lt $limit) { $running += @(Start-Suite $queue.Dequeue()) }
        Start-Sleep -Milliseconds 500
        $still = @()
        foreach ($r in $running) {
            if ($r.Proc.HasExited) { Finish-Suite $r; $limit = $width } else { $still += @($r) }
        }
        $running = $still
    }
}

# nativex is sharded (`nativex@K/N`, one process each, suites.txt), so its shards share the pool with the other suites
# instead of one process per core running alone at the end. A bare `nativex` argument is still the whole suite, alone.
$alone = @($suites | Where-Object { $_ -eq 'nativex' })
# checkfuzz times 300 generated programs under one alarm: it runs alone at the end, so the pool's load can't push it past it.
$late = @($suites | Where-Object { $_ -eq 'checkfuzz' })
Run-Pool @($suites | Where-Object { $_ -ne 'nativex' -and $_ -ne 'checkfuzz' }) $jobs
if ($alone.Count -gt 0) { Run-Pool $alone 1 }
if ($late.Count -gt 0) { Run-Pool $late 1 }
$times | Sort-Object Seconds -Descending | ForEach-Object { "$($_.Seconds)`t$($_.Suite)" } | Set-Content (Join-Path $out 'times.log')
# The shards of a suite must have run every item exactly once (all N shards, one total, ran counts add up, none empty).
if ($args.Count -eq 0 -and $fails -eq 0) {
    $sh = @(Get-ChildItem $out -Filter 'gate_*.log' | ForEach-Object { Get-LogLines $_.FullName | Where-Object { $_ -match '^SHARD ' } } | ForEach-Object { $f = $_ -split ' '; [pscustomobject]@{ Name = $f[1]; K = [int](($f[2] -split '/')[0]); N = [int](($f[2] -split '/')[1]); Total = [int]$f[4]; Ran = [int]$f[6] } })
    foreach ($g in ($sh | Group-Object Name)) {
        $n = $g.Group[0].N; $ks = @($g.Group | ForEach-Object { $_.K } | Sort-Object -Unique)
        $sum = ($g.Group | Measure-Object Ran -Sum).Sum
        $totals = @($g.Group | ForEach-Object { $_.Total } | Sort-Object -Unique)
        if ($g.Count -ne $n -or $ks.Count -ne $n -or $totals.Count -ne 1 -or $sum -ne $totals[0] -or @($g.Group | Where-Object { $_.Ran -eq 0 }).Count -gt 0) {
            $fails++; "RED shards of $($g.Name) do not cover it exactly once ($($g.Count) of $n shards, ran $sum of $($totals -join '/'))"
        }
    }
}
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'ps1-args-test.ps1') *> (Join-Path $out 'ps1_args.log')
if ($LASTEXITCODE -ne 0) { $fails++; 'RED ps1_args'; Get-LogLines (Join-Path $out 'ps1_args.log') | Select-Object -First 8 }
# One AIL started from Windows PowerShell 5.1 and from PowerShell 7 in turn, and the seed download nested in both.
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'test-two-shells.ps1') -Download *> (Join-Path $out 'two_shells.log')
if ($LASTEXITCODE -ne 0) { $fails++; 'RED two_shells'; Get-LogLines (Join-Path $out 'two_shells.log') | Select-Object -First 12 }
else { Get-LogLines (Join-Path $out 'two_shells.log') | Select-Object -Last 1 }
# The shipped commands with only git on PATH (ADR 1059).
$shipped = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'win-shipped-tools.ps1') 2>&1 | Out-String
if ($LASTEXITCODE -ne 0) { $fails++; 'RED shipped tools'; $shipped }
if ($fails -eq 0) { 'GATE GREEN' } else { "GATE RED ($fails failures); logs in $out" }
exit ([int]($fails -gt 0))
