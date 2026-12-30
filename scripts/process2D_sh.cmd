@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0process2D.ps1" %*
exit /b %ERRORLEVEL%

