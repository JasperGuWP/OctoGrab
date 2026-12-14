@echo off
setlocal

REM UTF-8 code page so Chinese tool output isn't mojibake in UTF-8 terminals.
chcp 65001 >nul

REM MSVC + Qt 6.8 development environment.
REM   scripts\devenv.bat                             open an interactive shell
REM   scripts\devenv.bat cmake --preset msvc-ninja   run one command in this environment
REM Override the defaults below with OCTOGRAB_QTDIR / OCTOGRAB_VSPATH.
REM Kept ASCII-only on purpose: cmd.exe parses this file in the OEM code page.

set "QTDIR=C:\Qt\6.8.3\msvc2022_64"
if not "%OCTOGRAB_QTDIR%"=="" set "QTDIR=%OCTOGRAB_QTDIR%"

set "VSPATH=C:\Program Files\Microsoft Visual Studio\2022\Community"
if not "%OCTOGRAB_VSPATH%"=="" set "VSPATH=%OCTOGRAB_VSPATH%"

set "VSDEVCMD=%VSPATH%\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" (
    echo [devenv] VsDevCmd.bat not found: %VSDEVCMD%
    echo [devenv] Set OCTOGRAB_VSPATH to your Visual Studio installation directory.
    exit /b 1
)
if not exist "%QTDIR%\lib\cmake\Qt6\Qt6Config.cmake" (
    echo [devenv] Qt 6 not found under: %QTDIR%
    echo [devenv] Set OCTOGRAB_QTDIR to the msvc2022_64 directory.
    exit /b 1
)

REM A PATH entry carrying literal double quotes (an NVIDIA PhysX installer leaves one
REM behind here) makes the VS dev scripts die with "\Windows was unexpected at this
REM time". Quotes are not needed in PATH entries, so drop them before handing over.
set PATH=%PATH:"=%

REM Deliberately not redirected. Redirecting VsDevCmd's stdout stops it from putting
REM cl.exe on PATH while still returning errorlevel 0, so the `where` below is the check
REM that actually means something. VsDevCmd prints two benign "path not found" lines on
REM stdout as it probes for optional components; ignore them.
REM The `where` below redirects to nul, not /dev/null: cmd.exe takes the latter for a
REM path and prints "The system cannot find the path specified" when \dev does not exist.
call "%VSDEVCMD%" -no_logo -arch=x64 -host_arch=x64
where cl.exe >nul 2>&1
if errorlevel 1 (
    echo [devenv] Visual Studio dev environment did not initialize; cl.exe is not on PATH.
    exit /b 1
)

for %%d in ("%QTDIR%\..\..") do set "QTROOT=%%~fd"
set "PATH=%QTDIR%\bin;%QTROOT%\Tools\CMake_64\bin;%QTROOT%\Tools\Ninja;%PATH%"
set "CMAKE_PREFIX_PATH=%QTDIR%"

if "%~1"=="" (
    echo [devenv] MSVC + Qt 6.8 ready. cmake, ninja, ctest and Qt tools are on PATH.
    cmd /k
) else (
    %*
)

endlocal & exit /b %errorlevel%
