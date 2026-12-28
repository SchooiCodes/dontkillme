@echo off
setlocal EnableExtensions

cd /d "%~dp0.."

where gcc >nul 2>nul || set "PATH=%USERPROFILE%\scoop\apps\mingw\current\bin;%PATH%"
where gcc >nul 2>nul
if errorlevel 1 (
    echo ERROR: gcc not found.
    exit /b 1
)

set "FLAGS=-std=c11 -Wall -Wextra -Wpedantic -D_WIN32_WINNT=0x0600 -DWIN32_LEAN_AND_MEAN"

gcc %FLAGS% -o test_policy.exe tests\test_policy.c src\policy.c src\model.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_autostop.exe tests\test_autostop.c src\autostop.c src\model.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_write_policy.exe tests\test_write_policy.c src\write_policy.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_wmi_result.exe tests\test_wmi_result.c src\backends\result.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_params.exe tests\test_params.c src\backends\params.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_thresholds.exe tests\test_thresholds.c src\thresholds.c src\policy.c src\model.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_settings.exe tests\test_settings.c src\settings.c src\thresholds.c src\model.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_snapshot.exe tests\test_snapshot.c src\snapshot.c src\policy.c src\model.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_log_policy.exe tests\test_log_policy.c src\log_policy.c src\autostop.c src\model.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_hist_load.exe tests\test_hist_load.c src\autostop.c src\model.c
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_restore.exe tests\test_restore.c src\restore_policy.c src\backends\controller.c src\backends\null_backend.c src\backends\dell_wmi_backend.c src\backends\result.c src\backends\params.c src\thresholds.c src\settings.c src\model.c -lole32 -loleaut32 -luser32 -lshell32 -ladvapi32
if errorlevel 1 exit /b 1
gcc %FLAGS% -o test_app.exe tests\test_app.c src\app.c src\policy.c src\restore_policy.c src\write_policy.c src\thresholds.c src\autostop.c src\log_policy.c src\snapshot.c src\settings.c src\model.c src\backends\controller.c src\backends\null_backend.c src\backends\dell_wmi_backend.c src\backends\result.c src\backends\params.c -lole32 -loleaut32 -luser32 -lshell32 -ladvapi32
if errorlevel 1 exit /b 1

.\test_policy.exe
if errorlevel 1 exit /b 1
.\test_autostop.exe
if errorlevel 1 exit /b 1
.\test_write_policy.exe
if errorlevel 1 exit /b 1
.\test_wmi_result.exe
if errorlevel 1 exit /b 1
.\test_params.exe
if errorlevel 1 exit /b 1
.\test_thresholds.exe
if errorlevel 1 exit /b 1
.\test_settings.exe
if errorlevel 1 exit /b 1
.\test_snapshot.exe
if errorlevel 1 exit /b 1
.\test_log_policy.exe
if errorlevel 1 exit /b 1
.\test_hist_load.exe
if errorlevel 1 exit /b 1
.\test_restore.exe
if errorlevel 1 exit /b 1
.\test_app.exe
if errorlevel 1 exit /b 1

echo ALL TESTS PASSED
