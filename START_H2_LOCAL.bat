@echo off
cd /d "%~dp0"
python -B run_local_h2.py
if errorlevel 1 pause
