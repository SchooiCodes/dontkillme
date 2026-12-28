#include "autostart.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "settings.h"

/* `schtasks /Create /SC ONLOGON` cannot override the Task Scheduler defaults, which
 * refuse to start on battery, kill the task on unplug and stop it after 72 hours. */
static const wchar_t k_task_xml[] =
    L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\n"
    L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\n"
    L"  <Triggers><LogonTrigger><UserId>%ls</UserId></LogonTrigger></Triggers>\n"
    L"  <Principals><Principal id=\"Author\"><UserId>%ls</UserId>"
    L"<LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel>"
    L"</Principal></Principals>\n"
    L"  <Settings><DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"
    L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
    L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit></Settings>\n"
    L"  <Actions Context=\"Author\"><Exec><Command>%ls</Command></Exec></Actions>\n"
    L"</Task>\n";

/* Uses the built-in schtasks.exe; no third-party library or new service. */
static bool run_schtasks(const wchar_t *arguments, DWORD *exit_code)
{
    wchar_t command[1024];
    wchar_t system_dir[MAX_PATH];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;

    if (GetSystemDirectoryW(system_dir, MAX_PATH) == 0u) {
        return false;
    }
    (void)_snwprintf(command, 1024, L"\"%ls\\schtasks.exe\" %ls", system_dir, arguments);
    command[1023] = L'\0';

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

/* '&' is the only XML-special character Windows allows in paths and user names. */
static void xml_escape(const wchar_t *in, wchar_t *out, size_t cap)
{
    size_t n = 0u;

    for (; *in != L'\0' && n + 6u < cap; ++in) {
        if (*in == L'&') {
            (void)wcscpy(out + n, L"&amp;");
            n += 5u;
        } else {
            out[n++] = *in;
        }
    }
    out[n] = L'\0';
}

static bool write_task_xml(const wchar_t *path)
{
    wchar_t raw[MAX_PATH];
    wchar_t domain[MAX_PATH];
    wchar_t name[MAX_PATH];
    wchar_t executable[MAX_PATH * 5];
    wchar_t user[MAX_PATH * 5];
    wchar_t account[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(NULL, raw, MAX_PATH);
    FILE *f;
    bool ok;

    if (n == 0u || n >= MAX_PATH ||
        GetEnvironmentVariableW(L"USERDOMAIN", domain, MAX_PATH) == 0u ||
        GetEnvironmentVariableW(L"USERNAME", name, MAX_PATH) == 0u) {
        return false;
    }
    (void)_snwprintf(account, MAX_PATH * 2, L"%ls\\%ls", domain, name);
    account[MAX_PATH * 2 - 1] = L'\0';
    xml_escape(raw, executable, MAX_PATH * 5);
    xml_escape(account, user, MAX_PATH * 5);

    f = _wfopen(path, L"w, ccs=UTF-16LE");
    if (f == NULL) {
        return false;
    }
    ok = fwprintf(f, k_task_xml, user, user, executable) > 0;
    return fclose(f) == 0 && ok;
}

bool dkn_autostart_set(bool enable)
{
    wchar_t xml[MAX_PATH];
    wchar_t arguments[768];
    DWORD code = (DWORD)-1;
    bool ok;

    if (!enable) {
        return run_schtasks(L"/Delete /TN \"DontKillMe\" /F", &code) && code == 0;
    }
    if (!dkn_data_path(xml, MAX_PATH, L"task.xml")) {
        return false;
    }
    (void)_snwprintf(arguments, 768, L"/Create /TN \"DontKillMe\" /XML \"%ls\" /F", xml);
    arguments[767] = L'\0';
    ok = write_task_xml(xml) && run_schtasks(arguments, &code) && code == 0;
    (void)DeleteFileW(xml);
    return ok;
}
