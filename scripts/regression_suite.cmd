@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0ps1\regression_suite.ps1" %*
exit /b %ERRORLEVEL%

