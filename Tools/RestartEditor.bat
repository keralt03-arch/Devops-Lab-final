@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Restart-AscensionEditor.ps1"
if errorlevel 1 pause
