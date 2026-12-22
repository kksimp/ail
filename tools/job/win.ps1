# The Windows half of kksimp/ail #2933 (app host) and #2934 (audio host). Never lands. From the repository root:
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\job\win.ps1
# Needs git and the .NET Framework only: no ail build, no desktop. Ends with one PR line each and JOB GREEN or JOB RED (N).
$main = 'ccd17f54f5c067318f88f8fdcf48877c7830fde1'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Set-Location $root
$app = Join-Path $root 'tools\app-host\windows'
$audio = Join-Path $root 'tools\audio-host\windows'
$appExe = Join-Path $app 'build\AILAppHost.exe'
$audioExe = Join-Path $audio 'build\ail-audio-host.exe'
$red = @{ 2933 = 0; 2934 = 0 }
$skip = @{ 2933 = 0; 2934 = 0 }
function Red($pr, $what) { "RED #$pr $what"; $red[$pr]++ }
function Skip($pr, $what) { "SKIP #$pr $what"; $skip[$pr]++ }
Remove-Item -ErrorAction SilentlyContinue $appExe, $audioExe

function Start-It($exe, $arguments) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo $exe
    $psi.Arguments = $arguments
    $psi.UseShellExecute = $false
    $psi.RedirectStandardInput = $true
    $psi.RedirectStandardOutput = $true
    $script:pending = $null
    return [System.Diagnostics.Process]::Start($psi)
}
# The next output line, or $null after $ms or at the end.
function Next-Line($p, $ms) {
    if ($null -eq $script:pending) { $script:pending = $p.StandardOutput.ReadLineAsync() }
    if (-not $script:pending.Wait($ms)) { return $null }
    $l = $script:pending.Result; $script:pending = $null
    return $l
}
function Send($p, $line) { $p.StandardInput.WriteLine($line); $p.StandardInput.Flush() }
function Stop-It($p) { $p.StandardInput.Close(); if (-not $p.WaitForExit(10000)) { $p.Kill() } }
function Smoke($dir) {
    $out = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $dir 'smoke.ps1') 2>&1 | ForEach-Object { "$_" }
    $script:smokeRc = $LASTEXITCODE
    return $out
}

'== app host'
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $app 'run.ps1')
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $appExe)) { Red 2933 'app host build' }
else {
    'app host: builds'
    # Scroll position and the Insert key, by messages posted to the canvas: no real mouse, keyboard or visible desktop.
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class Probe {
    delegate bool Each(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(Each e, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr p, Each e, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [StructLayout(LayoutKind.Sequential)] struct POINT { public int X, Y; }
    public static IntPtr[] Windows(int pid) {
        var all = new List<IntPtr>();
        EnumWindows(delegate(IntPtr h, IntPtr l) {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p == (uint)pid) EnumChildWindows(h, delegate(IntPtr c, IntPtr l2) { all.Add(c); return true; }, IntPtr.Zero);
            return true;
        }, IntPtr.Zero);
        return all.ToArray();
    }
    public static bool Wheel(IntPtr h, int x, int y) {
        var p = new POINT(); p.X = x; p.Y = y; ClientToScreen(h, ref p);
        return PostMessage(h, 0x20A, new IntPtr(-120 << 16), new IntPtr((p.Y << 16) | (p.X & 0xffff)));
    }
    public static bool Key(IntPtr h, int vk) { return PostMessage(h, 0x100, new IntPtr(vk), new IntPtr(1)); }
}
'@
    [void][Probe]::SetProcessDPIAware()
    $p = Start-It $appExe ''
    Send $p '{"v":1,"t":"view","title":"probe","focus":"","tree":{"kind":"Canvas","id":"cv","w":0,"h":0,"ops":[]}}'
    $windows = @(); $end = [DateTime]::Now.AddSeconds(20)
    while ($windows.Count -eq 0 -and [DateTime]::Now -lt $end) { Start-Sleep -Milliseconds 500; $windows = @([Probe]::Windows($p.Id)) }
    Start-Sleep -Seconds 1
    "windows inside the host: $($windows.Count)"
    if ($windows.Count -eq 0) { Skip 2933 'scroll and Insert: no window was made (no desktop)' }
    else {
        foreach ($h in $windows) { [void][Probe]::Wheel($h, 40, 30); [void][Probe]::Key($h, 0x7C); [void][Probe]::Key($h, 0x2D) } # F13, then Insert
        $scroll = @(); $keys = @(); $end = [DateTime]::Now.AddSeconds(8)
        while ([DateTime]::Now -lt $end) {
            $l = Next-Line $p 500
            if ($null -eq $l) { if ($p.HasExited) { break }; continue }
            if ($l.Contains('"kind":"scroll"')) { $scroll += $l; "line: $l" }
            if ($l.Contains('"kind":"key"')) { $keys += $l; "line: $l" }
        }
        $s = $scroll | Select-Object -First 1
        if (-not $s) { Red 2933 'no scroll event from a posted wheel message' }
        elseif ($s -match '"x":([0-9.]+)' -and [double]$Matches[1] -gt 0) {
            $x = [double]$Matches[1]
            # 40, 30 in pixels, divided by the screen's scale.
            if ($s -match '"y":([0-9.]+)' -and [Math]::Abs($x * 0.75 - [double]$Matches[1]) -le 1 -and $x -le 41) { 'scroll: has the pointer position' } else { Red 2933 "scroll position: $s" }
        }
        else { Red 2933 "scroll has no x: $s" }
        if ($keys.Count -ge 1 -and @($keys | Where-Object { -not $_.Contains('"text":"insert"') }).Count -eq 0) { 'keys: Insert is `insert`, F13 sends nothing' }
        else { Red 2933 "keys: wanted only insert, got $($keys.Count) lines" }
    }
    Stop-It $p

    # The full protocol smoke. It waits for a drawn frame, which a session with no desktop may never give, so a red
    # one is compared with main's own host on this machine.
    $out = Smoke $app
    if ($smokeRc -eq 0) { 'app host smoke: GREEN' }
    else {
        $mine = "$($out | Where-Object { $_ -match 'RED' } | Select-Object -Last 1)"
        "app host smoke, this branch: $mine"
        $src = Join-Path $app 'build\main-Host.cs'
        & cmd /c "git show ${main}:tools/app-host/windows/Host.cs > `"$src`""
        Copy-Item $appExe "$appExe.pr" -Force
        $csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
        & $csc /nologo /optimize /target:winexe /platform:x64 "/out:$appExe" /r:System.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll $src
        if ($LASTEXITCODE -ne 0) { $out | Select-Object -Last 15; Red 2933 "app host smoke (main's host did not build to compare)" }
        else {
            $base = Smoke $app
            $theirs = "$($base | Where-Object { $_ -match 'RED' } | Select-Object -Last 1)"
            "app host smoke, main:        $theirs"
            if ($smokeRc -ne 0 -and $mine -eq $theirs) { Skip 2933 'app host smoke: fails the same way on main, so it needs a desktop' }
            else { $out | Select-Object -Last 15; Red 2933 'app host smoke' }
        }
        Move-Item "$appExe.pr" $appExe -Force
    }
}

'== audio host'
$out = Smoke $audio
$out | Select-Object -Last 5
if ($smokeRc -ne 0) { Red 2934 'audio host build or smoke' }
else {
    # A real output, if the machine has one: 100 ms of silence, until all of it counts as heard.
    $p = Start-It $audioExe ''
    [void](Next-Line $p 10000)
    Send $p 'open_stream 48000 2'
    $l = Next-Line $p 10000
    "open: $l"
    if ($l -ne 'ok') { Skip 2934 'real output: this machine has none' }
    else {
        Send $p ('write ' + [Convert]::ToBase64String((New-Object byte[] 19200)))
        "write: $(Next-Line $p 10000)"
        $last = -1; $done = $false; $bad = $null; $end = [DateTime]::Now.AddSeconds(8)
        while (-not $done -and -not $bad -and [DateTime]::Now -lt $end) {
            Send $p 'clock'
            $l = Next-Line $p 10000
            if ($l -notmatch '^played (\d+) buffered (\d+) routes \d+ delay \d+$') { $bad = "status line: $l"; break }
            $n = [int]$Matches[1]; $b = [int]$Matches[2]
            if ($n -lt $last) { $bad = "played went back from $last to $n" }
            if ($n + $b -ne 4800) { $bad = "played and buffered are not 4800: $l" }
            $last = $n; $done = $n -eq 4800
            Start-Sleep -Milliseconds 20
        }
        "last: $l"
        if ($bad) { Red 2934 $bad } elseif (-not $done) { Red 2934 'the silence was never all heard' } else { 'real output: all heard, and the clock never went back' }
        Send $p 'close_stream'
        "close: $(Next-Line $p 10000)"
    }
    Stop-It $p
}

'== result'
foreach ($n in 2933, 2934) { "#${n}: $(if ($red[$n]) { "RED ($($red[$n]))" } elseif ($skip[$n]) { "GREEN, $($skip[$n]) skipped" } else { 'GREEN' })" }
$r = $red[2933] + $red[2934]
if ($r) { "JOB RED ($r)"; exit 1 }
'JOB GREEN'
exit 0
