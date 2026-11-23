@echo off
cd /d "%~dp0"
if exist ".venv\Scripts\pythonw.exe" (
    start "" ".venv\Scripts\pythonw.exe" waveform.py
) else (
    echo Create a Python environment in this folder and install requirements.txt.
    pause
)
