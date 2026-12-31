@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0ps1\process2D.ps1" %*
exit /b %ERRORLEVEL%

