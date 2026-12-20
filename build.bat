@echo off
setlocal EnableExtensions

cd /d "%~dp0"

echo ========================================================
echo   Building CleanMemory.exe (Standalone All-in-One Build)
echo   Target: Windows 7 / 8 / 8.1 / 10 / 11 / Server (x64)
echo ========================================================
echo.

where cl.exe >nul 2>nul
if not errorlevel 1 goto :toolchain_ready

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" goto :query_vswhere
set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" goto :query_vswhere
goto :fallback_paths

:query_vswhere
set "VSINSTALL="
set "VCVARS="
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do set "VSINSTALL=%%I"
if not defined VSINSTALL goto :fallback_paths
if not exist "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" goto :fallback_paths
set "VCVARS=%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat"
goto :call_vcvars

:fallback_paths
set "VCVARS="
call :find_vcvars
if not defined VCVARS goto :missing_vcvars

:call_vcvars
echo Using toolchain: %VCVARS%
call "%VCVARS%" >nul
if errorlevel 1 (
    echo [ERROR] Failed to initialize the Visual Studio x64 build environment.
    exit /b 1
)

:toolchain_ready
where cl.exe >nul 2>nul
if errorlevel 1 (
    echo [ERROR] cl.exe was not found in PATH.
    exit /b 1
)
where rc.exe >nul 2>nul
if errorlevel 1 (
    echo [ERROR] rc.exe was not found in PATH.
    exit /b 1
)

:: CFLAGS:
:: /MT            - Statically link the C runtime (no VC++ Redistributable needed)
:: /O2 /GL /Gw    - Speed optimization, whole-program optimization, global data optimization
:: /W4 /WX        - Strict warnings, treated as errors
:: /GS /guard:cf  - Stack security checks and Control Flow Guard
:: /utf-8         - Source and execution character set is UTF-8
:: /std:c17       - Modern C standard
set "CFLAGS=/nologo /MT /O2 /W4 /WX /GS /GL /Gw /GF /Gy /Oi /guard:cf /utf-8 /std:c17 /DUNICODE /D_UNICODE /DNDEBUG /c"

:: LFLAGS:
:: /SUBSYSTEM:WINDOWS,6.01 - GUI app, subsystem version 6.01 (Windows 7+)
:: /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /GUARD:CF /CETCOMPAT - Binary mitigations
:: /LTCG /OPT:REF /OPT:ICF - Link-time code generation and dead-code folding
set "LFLAGS=/nologo /MACHINE:X64 /SUBSYSTEM:WINDOWS,6.01 /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /GUARD:CF /CETCOMPAT /RELEASE /OPT:REF /OPT:ICF /LTCG /MANIFEST:NO /OUT:CleanMemory.exe"

echo [1/3] Compiling resources (icon + manifest + version)...
rc.exe /nologo /fo resource.res resource.rc
if errorlevel 1 goto :build_failed

echo [2/3] Compiling main.c...
cl.exe %CFLAGS% main.c /Fo:main.obj
if errorlevel 1 goto :build_failed

echo [3/3] Linking CleanMemory.exe...
link.exe main.obj resource.res %LFLAGS%
if errorlevel 1 goto :build_failed

del /q main.obj resource.res 2>nul

echo.
echo ========================================================
echo   Build Completed Successfully!
echo   - Executable:   CleanMemory.exe (Standalone Single File)
echo   - Architecture: x64
echo   - Static CRT:   Embedded (/MT - no VC++ Runtime required)
echo   - Subsystem:    6.01 (Windows 7 / Server 2008 R2+)
echo   - Warnings:     /W4 + /WX (warnings treated as errors)
echo   - Requires DLL: None (all features built-in)
echo ========================================================
exit /b 0

:missing_vcvars
echo [ERROR] Visual Studio C++ Build Tools were not found.
echo         Install "Desktop development with C++" for Visual Studio 2022
echo         or newer, or run this script from a Developer Command Prompt.
exit /b 1

:build_failed
echo.
echo [ERROR] Build failed.
exit /b 1

:find_vcvars
for %%E in (BuildTools Community Professional Enterprise) do (
    for %%Y in (18 2022) do (
        if not defined VCVARS if exist "%ProgramFiles%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%ProgramFiles%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat"
        if not defined VCVARS if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%ProgramFiles(x86)%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat"
    )
)
exit /b 0
