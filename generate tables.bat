@echo off
setlocal
cd /d "%~dp0"

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
if not defined VSINSTALL (
    echo Visual Studio C++ build tools were not found.
    pause
    exit /b 1
)
call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist build mkdir build
cl /nologo /EHsc /MD /std:c++17 /O2 /Fo"build\\" /Fe"build\generate_tables.exe" shared\generate_tables.cpp shared\pruning_tables.cpp phase_one\phase_one_symetries.cpp phase_one\phase_one_pruner_table.cpp phase_two\phase_two_symetries.cpp phase_two\phase_two_pruner_table.cpp
if errorlevel 1 (
    echo Build failed.
    pause
    exit /b 1
)

del /q pruning_tables\*.bin 2>nul
build\generate_tables.exe
pause
