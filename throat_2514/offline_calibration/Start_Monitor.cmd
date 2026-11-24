@echo off
setlocal
set "PY=%~dp0..\matching_algorithm\.venv\Scripts\python.exe"
if not exist "%PY%" (
    echo Install matching_algorithm Python dependencies first.
    pause
    exit /b 1
)
"%PY%" "%~dp0usb_monitor.py" %*
if errorlevel 1 pause
