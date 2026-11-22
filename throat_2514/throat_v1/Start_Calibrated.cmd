@echo off
cd /d "%~dp0"
if exist ".venv\Scripts\pythonw.exe" (
    start "" ".venv\Scripts\pythonw.exe" calibrated_live.py
) else if exist "..\Throat_FS2514\.venv\Scripts\pythonw.exe" (
    start "" "..\Throat_FS2514\.venv\Scripts\pythonw.exe" calibrated_live.py
) else (
    echo Create a Python environment and install requirements.txt.
    pause
)
