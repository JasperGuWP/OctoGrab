@echo off
setlocal

REM Assemble the single-directory Windows release for OctoGrab.
REM Run it inside the dev environment so cmake / ninja / windeployqt are on PATH:
REM   scripts\devenv.bat scripts\package.bat
REM Output:
REM   out\OctoGrab-win64\        unzip-and-run folder (octograb.exe at the root)
REM   out\OctoGrab-win64.zip     the same folder, zipped
REM Kept ASCII-only on purpose: cmd.exe parses this file in the OEM code page.

where cmake >nul 2>&1
if errorlevel 1 (
    echo [package] cmake is not on PATH. Run this through the dev environment:
    echo [package]   scripts\devenv.bat scripts\package.bat
    exit /b 1
)

pushd "%~dp0.." || exit /b 1

set "OUT=%CD%\out"
set "STAGE=%OUT%\OctoGrab-win64"
set "ZIP=%OUT%\OctoGrab-win64.zip"
set "LOGDIR=%CD%\build"
if not exist "%LOGDIR%" mkdir "%LOGDIR%"

echo [package] Configuring (msvc-ninja)...
cmake --preset msvc-ninja > "%LOGDIR%\package-configure.log" 2>&1
if errorlevel 1 (
    echo [package] Configure failed. Last lines:
    powershell -NoProfile -Command "Get-Content -Tail 30 -LiteralPath '%LOGDIR%\package-configure.log'"
    popd & endlocal & exit /b 1
)

echo [package] Building...
cmake --build --preset msvc-ninja > "%LOGDIR%\package-build.log" 2>&1
if errorlevel 1 (
    echo [package] Build failed. Last lines:
    powershell -NoProfile -Command "Get-Content -Tail 40 -LiteralPath '%LOGDIR%\package-build.log'"
    popd & endlocal & exit /b 1
)

echo [package] Staging into %STAGE% ...
if exist "%STAGE%" rmdir /s /q "%STAGE%"
if exist "%ZIP%" del /q "%ZIP%"
if not exist "%OUT%" mkdir "%OUT%"
cmake --install build\msvc-ninja --prefix "%STAGE%" > "%LOGDIR%\package-install.log" 2>&1
if errorlevel 1 (
    echo [package] Install failed. Last lines:
    powershell -NoProfile -Command "Get-Content -Tail 30 -LiteralPath '%LOGDIR%\package-install.log'"
    popd & endlocal & exit /b 1
)

echo [package] Deploying Qt runtime with windeployqt...
windeployqt --release --no-compiler-runtime --no-translations --qmldir src\app --qmldir src\ui "%STAGE%\octograb.exe" > "%LOGDIR%\package-deploy.log" 2>&1
if errorlevel 1 (
    echo [package] windeployqt failed. Last lines:
    powershell -NoProfile -Command "Get-Content -Tail 40 -LiteralPath '%LOGDIR%\package-deploy.log'"
    popd & endlocal & exit /b 1
)

REM Ship the MSVC runtime app-local so the folder runs on a clean machine without
REM installing anything. windeployqt drops vc_redist.x64.exe (a ~25 MB one-time
REM installer) unless told otherwise, hence --no-compiler-runtime above; app-local
REM DLLs are what "unzip and run" means. VsDevCmd sets VCToolsRedistDir, and the CRT
REM folder name carries the toolset version (VC143 / VC145 / ...), so glob it.
if defined VCToolsRedistDir (
    for /d %%D in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do (
        echo [package] Copying app-local MSVC runtime from %%~nxD ...
        copy /y "%%D\*.dll" "%STAGE%\" >nul
    )
)
REM octograb.exe links the release CRT dynamically (dumpbin: VCRUNTIME140, VCRUNTIME140_1,
REM MSVCP140). If those are not next to it, a clean machine without the VC++ redist gets a
REM missing-DLL dialog instead of the app. Fail loudly rather than ship a package that only
REM looks complete -- the copy above no-ops silently if VCToolsRedistDir is unset or the
REM CRT folder name ever stops matching the glob.
for %%F in (vcruntime140.dll vcruntime140_1.dll msvcp140.dll) do (
    if not exist "%STAGE%\%%F" (
        echo [package] ERROR: app-local MSVC runtime incomplete; missing %%F
        echo [package]        VCToolsRedistDir="%VCToolsRedistDir%"
        popd & endlocal & exit /b 1
    )
)

REM Zip with the system bsdtar (System32\tar.exe), not the Git-for-Windows GNU tar that
REM may sit earlier on PATH: GNU tar cannot write .zip and mistakes "out" for a host.
echo [package] Zipping...
"%SystemRoot%\System32\tar.exe" -a -c -f "%ZIP%" -C "%OUT%" OctoGrab-win64
if errorlevel 1 (
    echo [package] Zip step failed; the folder %STAGE% is still usable as-is.
    popd & endlocal & exit /b 1
)

echo.
echo [package] Done.
echo [package]   Folder: %STAGE%\octograb.exe
echo [package]   Zip:    %ZIP%
echo [package] Still to be checked by hand on this package (see the ticket):
echo [package]   five closed loops, first-run provisioning, WeChat UAC elevation.

popd
endlocal
exit /b 0
