@echo off
REM ===========================================
REM Build and run PCGames project
REM ===========================================

REM Ensure running as Administrator for Chocolatey installs
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Please run this script as Administrator.
    exit /b 1
)

REM Check dependencies
where cmake  >nul 2>nul || choco install cmake -y
where g++    >nul 2>nul || choco install mingw -y
where git    >nul 2>nul || choco install git -y
where python >nul 2>nul || choco install python -y

REM Install/update Python dependencies for update_sheet.py
pip install -q -r requirements.txt

REM Clean build folder
if exist build rmdir /s /q build
mkdir build
cd build

REM Configure project with MinGW Makefiles, output exe to root
cmake -G "MinGW Makefiles" -DCMAKE_RUNTIME_OUTPUT_DIRECTORY=.. -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ..

REM Build with mingw32-make
mingw32-make || exit /b 1

cd ..

REM Run the program with arguments (source_dir)
PCGames.exe %1
