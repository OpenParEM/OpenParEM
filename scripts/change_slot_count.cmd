@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0change_slot_count.ps1" %*
