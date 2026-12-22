# The Windows half: both hosts build, both smoke scripts. From the repository root: powershell -File tools\job\win.ps1
$r = 0
& tools\app-host\windows\run.ps1; if ($LASTEXITCODE) { 'RED app host build'; $r++ }
powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\smoke.ps1; if ($LASTEXITCODE) { 'RED app host smoke'; $r++ }
powershell -NoProfile -ExecutionPolicy Bypass -File tools\audio-host\windows\smoke.ps1; if ($LASTEXITCODE) { 'RED audio host smoke'; $r++ }
# The real output's delay, if there is one (nothing is played).
"open_stream 48000 2`nclock`nclose_stream" | & tools\audio-host\windows\build\ail-audio-host.exe
if ($r) { "JOB RED ($r)" } else { 'JOB GREEN' }
