@echo off
REM One-shot setup for the r-index project on Windows: fetches the C++
REM dependency, builds the engine, and creates the Python environment.
setlocal
cd /d "%~dp0"

echo [1/3] fetching the SDSL C++ dependency if missing
if not exist vendor\sdsl-lite git clone --depth 1 https://github.com/xxsds/sdsl-lite vendor\sdsl-lite
if errorlevel 1 exit /b 1

echo [2/3] building the r-index engine
cmake -S . -B build
if errorlevel 1 exit /b 1
cmake --build build --config Release
if errorlevel 1 exit /b 1

echo [3/3] creating the Python environment for the demo
if not exist .venv python -m venv .venv
if errorlevel 1 exit /b 1
.venv\Scripts\python -m pip install -r requirements.txt
if errorlevel 1 exit /b 1

echo.
echo Setup complete. Launch the demo with:
echo     scripts\run_app.sh   (under Git Bash or WSL)
