@echo off
cd /d "%~dp0"
if exist ".venv\Scripts\pythonw.exe" (
    start "" ".venv\Scripts\pythonw.exe" record_words.py --short-pair
) else if exist "..\Throat_FS2514\.venv\Scripts\pythonw.exe" (
    start "" "..\Throat_FS2514\.venv\Scripts\pythonw.exe" record_words.py --short-pair
) else (
    echo Create a Python environment in this folder and install requirements.txt.
    pause
)

