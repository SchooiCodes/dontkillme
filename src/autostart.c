#include "autostart.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

#define DKM_TASK_NAME L"DontKillMe"
#define DKM_SCHTASKS L"C:\\Windows\\System32\\schtasks.exe"

/* Uses the built-in schtasks.exe; no third-party library or new service. */
static bool run_schtasks(const wchar_t *arguments, DWORD *exit_code)
{
    wchar_t command[1024];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;

    (void)_snwprintf(command, 1024, L"%s %s", DKM_SCHTASKS, arguments);

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    memset(&pi, 0, sizeof(pi));

    if (!CreateProcessW(NULL, command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL,
                        &si, &pi)) {
        return false;
    }
    (void)WaitForSingleObject(pi.hProcess, INFINITE);
    if (exit_code != NULL) {
        if (!GetExitCodeProcess(pi.hProcess, exit_code)) {
            *exit_code = (DWORD)-1;
        }
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

bool dkn_autostart_is_enabled(void)
{
    DWORD code = (DWORD)-1;

    if (!run_schtasks(L"/Query /TN \"DontKillMe\"", &code)) {
        return false;
    }
    return code == 0;
}

bool dkn_autostart_set(bool enable)
{
    wchar_t executable[MAX_PATH];
    wchar_t arguments[768];
    DWORD code = (DWORD)-1;

    if (!enable) {
        if (!run_schtasks(L"/Delete /TN \"DontKillMe\" /F", &code)) {
            return false;
        }
        return code == 0;
    }

    if (GetModuleFileNameW(NULL, executable, MAX_PATH) == 0) {
        return false;
    }
    /* /RL HIGHEST makes the logon task run elevated without a UAC prompt. */
    (void)_snwprintf(arguments, 768,
                     L"/Create /TN \"DontKillMe\" /TR \"\\\"%ls\\\"\" "
                     L"/SC ONLOGON /RL HIGHEST /F", executable);
    if (!run_schtasks(arguments, &code)) {
        return false;
    }
    return code == 0;
}
