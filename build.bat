@echo off
setlocal EnableExtensions

cd /d "%~dp0"

rem Prefer gcc on PATH; fall back to the Scoop MinGW-w64 install.
where gcc >nul 2>nul || set "PATH=%USERPROFILE%\scoop\apps\mingw\current\bin;%PATH%"
where gcc >nul 2>nul
if errorlevel 1 (
    echo ERROR: gcc not found. Install MinGW-w64 and add its bin directory to PATH.
    exit /b 1
)

windres -O coff -i src\app.rc -o app.res
if errorlevel 1 (
    echo RESOURCE FAILED
    exit /b 1
)

gcc -std=c11 -Wall -Wextra -Wpedantic -mwindows ^
    -D_WIN32_WINNT=0x0600 -DWIN32_LEAN_AND_MEAN -DNOMINMAX ^
    -o DontKillMe.exe ^
    src\main.c src\app.c src\tray.c src\settings.c src\selftest.c src\autostart.c src\battery.c src\policy.c src\restore_policy.c src\write_policy.c src\thresholds.c src\autostop.c src\model.c src\snapshot.c src\log_policy.c ^
    src\backends\controller.c src\backends\null_backend.c src\backends\dell_wmi_backend.c src\backends\result.c src\backends\params.c app.res ^
    -luser32 -lshell32 -ladvapi32 -lole32 -loleaut32

if errorlevel 1 (
    echo BUILD FAILED
    exit /b 1
)
echo BUILD OK: DontKillMe.exe
