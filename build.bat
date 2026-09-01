@echo off
setlocal enabledelayedexpansion

echo ========================================================
echo   Building CleanMemory.exe (Clean Production Build)
echo ========================================================

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"

cd /d "%~dp0"

rc.exe /nologo /fo resource.res resource.rc

set CFLAGS=/nologo /O2 /W3 /GS /GL /GF /Gy /Oi /guard:cf /DUNICODE /D_UNICODE /DNDEBUG /c
set LFLAGS=/nologo /SUBSYSTEM:WINDOWS /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /RELEASE /OPT:REF /OPT:ICF /LTCG /CETCOMPAT /MANIFEST:NO /OUT:CleanMemory.exe

cl.exe %CFLAGS% main.c /Fo:main.obj
link.exe main.obj resource.res %LFLAGS%

del /q *.obj *.res 2>nul

echo ========================================================
echo   Build Completed Successfully: CleanMemory.exe
echo ========================================================
