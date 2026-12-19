@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set PYTHONUTF8=1
set PYTHONDONTWRITEBYTECODE=1
python -c "import sys;sys.exit(sys.version_info[:2] < (3,10))" >nul 2>&1
if errorlevel 1 (
  echo Can Python 3.10 tro len va lenh python trong PATH.
  pause
  exit /b 1
)
python -B start_demo.py
if errorlevel 1 (
  echo Khong the khoi dong. Kiem tra thu muc da giai nen va cong may chu.
  pause
  exit /b 1
)
