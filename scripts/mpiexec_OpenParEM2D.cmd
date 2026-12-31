@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0ps1\OpenParEM2D.ps1" %*
exit /b %ERRORLEVEL%

