@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0ps1\change_slot_count.ps1" %*
