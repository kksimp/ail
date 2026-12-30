@echo off
rem Lets a program (ail test, tools) start `ail` on Windows: the PowerShell wrapper has no .exe of its own.
rem PowerShell's -File refuses a lone - before the script runs, so it goes as a word that ail.ps1 turns back.
setlocal DisableDelayedExpansion
set AIL_CMDLINE= %* 
setlocal EnableDelayedExpansion
set "AIL_CMDLINE=!AIL_CMDLINE: - = --ail-lone-dash !"
set "AIL_CMDLINE=!AIL_CMDLINE: - = --ail-lone-dash !"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0ail.ps1" !AIL_CMDLINE!
exit /b %ERRORLEVEL%
