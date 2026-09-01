@echo off
setlocal enabledelayedexpansion

echo ========================================================
echo   Building CleanMemory.exe (Production Signed Build)
echo ========================================================

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"

cd /d "%~dp0"

rc.exe /nologo /fo resource.res resource.rc

set CFLAGS=/nologo /O2 /W3 /GS /GL /GF /Gy /Oi /guard:cf /DUNICODE /D_UNICODE /DNDEBUG /c
set LFLAGS=/nologo /SUBSYSTEM:WINDOWS /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /RELEASE /OPT:REF /OPT:ICF /LTCG /CETCOMPAT /MANIFEST:NO /OUT:CleanMemory.exe

cl.exe %CFLAGS% main.c /Fo:main.obj
link.exe main.obj resource.res %LFLAGS%

if exist "CleanMemory.pfx" (
    echo Signing CleanMemory.exe with Authenticode Digital Signature...
    "C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\signtool.exe" sign /f "CleanMemory.pfx" /p "CleanMemoryPass123" /fd SHA256 /d "CleanMemory Standalone Utility" /du "https://github.com/phwyverysad/CleanMemory" "CleanMemory.exe"
)

del /q *.obj *.res 2>nul

echo ========================================================
echo   Build and Signing Completed: CleanMemory.exe
echo ========================================================
