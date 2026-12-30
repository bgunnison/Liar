@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
set "DEST=C:\ProgramData\vstplugins"
set "RESULT=1"
for %%I in ("%DEST%") do set "DEST=%%~fI"

rem Check both builds before replacing either installed plugin.
for %%C in (Debug Release) do (
    if not exist "%ROOT%build\VST3\%%C\Liar.vst3\Contents\x86_64-win\Liar.vst3" (
        echo Missing %%C build. Run build.bat first.
        goto :done
    )
)

if not exist "%DEST%\" mkdir "%DEST%"
if not exist "%DEST%\" (
    echo Could not create "%DEST%".
    goto :done
)

call :install Debug DebugLiar
if errorlevel 1 goto :done
call :install Release Liar
if errorlevel 1 goto :done

echo.
echo Installed Debug Liar and Liar to "%DEST%".
echo Rescan plugins in your host if needed.
set "RESULT=0"

:done
echo.
pause
exit /b %RESULT%

:install
rem Only these two plugin bundles may be replaced.
if not "%~2"=="DebugLiar" if not "%~2"=="Liar" exit /b 1
for %%I in ("%DEST%\%~2.vst3") do set "TARGET=%%~fI"
if /i not "%TARGET%"=="%DEST%\%~2.vst3" exit /b 1

if exist "%TARGET%\" rmdir /s /q "%TARGET%"
if exist "%TARGET%\" (
    echo Could not replace "%TARGET%". Close hosts using Liar and try again.
    exit /b 1
)

xcopy /e /i /y /q "%ROOT%build\VST3\%~1\Liar.vst3" "%TARGET%"
if errorlevel 1 (
    echo Failed to copy the %~1 bundle.
    exit /b 1
)

rem Windows VST3 bundles require the binary to match the bundle name.
if "%~1"=="Debug" (
    ren "%TARGET%\Contents\x86_64-win\Liar.vst3" "DebugLiar.vst3"
    if errorlevel 1 (
        echo Failed to name the Debug binary.
        exit /b 1
    )
)
exit /b 0
