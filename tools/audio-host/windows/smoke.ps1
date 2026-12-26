# Headless check of the Windows audio host's protocol (std.audio.9): it must
# say `ready`, reject an unknown request, and finish a play of no samples,
# none of which needs a sound device. Builds the host first. From the
# repository root: tools\audio-host\windows\smoke.ps1
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
& (Join-Path $here 'run.ps1')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$exe = Join-Path $here 'build\ail-audio-host.exe'
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $exe
$psi.RedirectStandardInput = $true
$psi.RedirectStandardOutput = $true
$psi.UseShellExecute = $false
# With a UTF-8 console, Windows PowerShell writes a byte-order mark to the host before the
# first line; it is no part of the request (#3193). Without a console there is none to set.
$console = $null
try { $console = [Console]::InputEncoding; [Console]::InputEncoding = New-Object System.Text.UTF8Encoding $true } catch { }
$p = [System.Diagnostics.Process]::Start($psi)
if ($console) { try { [Console]::InputEncoding = $console } catch { } }
function Expect($want) {
    $got = $p.StandardOutput.ReadLine()
    if ($got -ne $want) { [Console]::Error.WriteLine("audio-host smoke: wanted '$want', got '$got'"); $p.Kill(); exit 1 }
}
Expect 'ready'
$p.StandardInput.WriteLine('clock'); Expect 'error no stream open'
$p.StandardInput.WriteLine('bogus'); Expect 'error unknown request'
$p.StandardInput.WriteLine('play 44100 1'); Expect 'done'
$p.StandardInput.Close()
if (-not $p.WaitForExit(5000)) { $p.Kill(); [Console]::Error.WriteLine('audio-host smoke: the host did not exit'); exit 1 }
# Streaming (std.audio.12) on the silent clock: no sound card needed.
$psi.Arguments = '--null'
$p = [System.Diagnostics.Process]::Start($psi)
Expect 'ready'
$p.StandardInput.WriteLine('open_stream 8000 1'); Expect 'ok'
$p.StandardInput.WriteLine('write AAAAAAAAAAA='); $got = $p.StandardOutput.ReadLine()
if ($got -notmatch '^played \d+ buffered \d+ routes 0 delay 0$') { [Console]::Error.WriteLine("audio-host smoke: bad write reply '$got'"); $p.Kill(); exit 1 }
$p.StandardInput.WriteLine('flush'); Expect 'played 0 buffered 0 routes 0 delay 0'
$p.StandardInput.WriteLine('close_stream'); Expect 'ok'
$p.StandardInput.Close()
if (-not $p.WaitForExit(5000)) { $p.Kill(); [Console]::Error.WriteLine('audio-host smoke: the null host did not exit'); exit 1 }
# A device that goes away under a stream and comes back (std.audio.14), on the pretend one.
$psi.Arguments = ''
$psi.EnvironmentVariables['AIL_AUDIO_FAKE'] = '1'
$p = [System.Diagnostics.Process]::Start($psi)
Expect 'ready'
$p.StandardInput.WriteLine('open_stream 8000 1'); Expect 'ok'
$p.StandardInput.WriteLine('unplug'); Expect 'ok'
$p.StandardInput.WriteLine('write AAAAAAAAAAA='); Expect 'error no device'
$p.StandardInput.WriteLine('clock'); Expect 'played 0 buffered 0 routes 0 delay 0'
$p.StandardInput.WriteLine('plug'); Expect 'ok'
$p.StandardInput.WriteLine('write AAAAAAAAAAA='); $got = $p.StandardOutput.ReadLine()
if ($got -notmatch ' routes 1 delay 0$') { [Console]::Error.WriteLine("audio-host smoke: the device did not come back: '$got'"); $p.Kill(); exit 1 }
$p.StandardInput.WriteLine('close_stream'); Expect 'ok'
$p.StandardInput.Close()
if (-not $p.WaitForExit(5000)) { $p.Kill(); [Console]::Error.WriteLine('audio-host smoke: the host did not exit'); exit 1 }
Write-Output 'audio-host smoke: GREEN'
