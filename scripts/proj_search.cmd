@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0ps1\proj_search.ps1" %*
