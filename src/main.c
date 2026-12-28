#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <shellapi.h>

#include "app.h"
#include "autostart.h"
#include "backends/controller.h"
#include "selftest.h"
#include "settings.h"
#include "tray.h"

static App *g_crash_app = NULL;

static void attach_console(void)
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;

    /* Leave redirects (pipe or file) and an existing console alone. */
    if (output != INVALID_HANDLE_VALUE) {
        DWORD type = GetFileType(output);
        if (GetConsoleMode(output, &mode) || type == FILE_TYPE_PIPE || type == FILE_TYPE_DISK) {
            return;
        }
    }
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
        (void)AllocConsole();
    }
    /* Only stdout is redirected; leave stderr alone so `2>&1` still works. */
    (void)freopen("CONOUT$", "w", stdout);
}

/* Read-only diagnostic. Calls detect() but never SetAttribute or any write. */
static int run_probe(void)
{
    DknBackendProbe probes[4];
    DknController *controller;
    DknChargeState state;
    int count;
    int i;

    attach_console();
    printf("Don't Kill Me -- backend probe (read-only)\n");

    {
        char diagnostic[512];
        dkn_dell_diagnose(diagnostic, sizeof(diagnostic));
        printf("  dell detail: %s\n", diagnostic);
    }

    count = dkn_controller_probe_all(probes, 4);
    for (i = 0; i < count; ++i) {
        printf("  %-32s detect=%-3s  %s\n", probes[i].name,
               probes[i].detected ? "YES" : "NO", probes[i].detail);
    }

    controller = dkn_controller_create();
    if (controller == NULL) {
        printf("Selected backend: unavailable\n");
        return 1;
    }
    printf("Selected backend: %s\n", dkn_controller_name(controller));
    if (dkn_controller_read_state(controller, &state)) {
        printf("Current charge limit: mode=%s start=%d%% stop=%d%%\n", state.mode,
               state.start_pct, state.stop_pct);
    } else {
        printf("Current charge limit: unavailable (no hardware control)\n");
    }
    dkn_controller_destroy(controller);
    return 0;
}

/* Test hook for the Start with Windows logon task. */
static int run_autostart(const wchar_t *action)
{
    bool on = wcscmp(action, L"on") == 0;

    attach_console();
    if (on || wcscmp(action, L"off") == 0) {
        bool ok = dkn_autostart_set(on);
        printf("%s logon task: %s\n", on ? "Create" : "Delete", ok ? "OK" : "FAILED");
        return ok ? 0 : 1;
    }
    printf("Logon task present: %s\n", dkn_autostart_is_enabled() ? "YES" : "NO");
    return 0;
}

/* False when an original limit is saved but could not be put back. Without a
 * detected backend the controller has nothing to do, which is not a success then. */
static bool restore_original(DknController *controller)
{
    return dkn_controller_restore(controller) &&
           (dkn_controller_supported(controller) || !dkn_settings_has_backup());
}

/* Explicit restore without touching tray settings or local files. */
static int run_restore(void)
{
    DknController *controller;
    DknChargeState state;
    bool ok;

    attach_console();
    printf("Don't Kill Me -- restore saved BIOS limit\n");
    controller = dkn_controller_create();
    if (controller == NULL) {
        printf("Restore: FAILED (no backend)\n");
        return 1;
    }
    if (dkn_controller_read_state(controller, &state)) {
        printf("Before: mode=%s start=%d%% stop=%d%%\n", state.mode, state.start_pct,
               state.stop_pct);
    }
    ok = restore_original(controller);
    printf("Restore: %s\n", ok ? "OK" : "FAILED");
    if (dkn_controller_read_state(controller, &state)) {
        printf("After:  mode=%s start=%d%% stop=%d%%\n", state.mode, state.start_pct,
               state.stop_pct);
    }
    dkn_controller_destroy(controller);
    return ok ? 0 : 1;
}

/* Elevated, no-tray first test: validate, write, read back, report. */
static int run_apply(int start, int stop)
{
    DknController *controller;
    DknChargeState before;
    DknChargeState after;
    bool readable;

    attach_console();
    printf("Don't Kill Me -- apply thresholds (elevated)\n");

    if (start < 50 || start > 95 || stop < 55 || stop > 100 || stop - start < 5) {
        printf("Invalid range: start must be 50-95, stop 55-100, and stop-start >= 5.\n");
        printf("Requested: start=%d stop=%d\n", start, stop);
        return 1;
    }

    controller = dkn_controller_create();
    if (controller == NULL || !dkn_controller_supported(controller)) {
        printf("Dell backend unavailable; nothing was written.\n");
        if (controller != NULL) {
            dkn_controller_destroy(controller);
        }
        return 1;
    }

    readable = dkn_controller_read_state(controller, &before);
    if (readable) {
        printf("Before: mode=%s start=%d%% stop=%d%%\n", before.mode, before.start_pct,
               before.stop_pct);
    }

    if (!dkn_controller_set_thresholds(controller, stop, start)) {
        printf("FAILED: thresholds rejected locally; nothing was written.\n");
        dkn_controller_destroy(controller);
        return 1;
    }
    if (!dkn_controller_set_charge_enabled(controller, false)) {
        printf("FAILED: BIOS write failed. Raw step diagnostics were printed to stdout "
               "(FAILED_STEP identifies the step). Notify-only would be used in the app.\n");
        dkn_controller_destroy(controller);
        return 1;
    }

    if (dkn_controller_read_state(controller, &after)) {
        printf("After:  mode=%s start=%d%% stop=%d%%\n", after.mode, after.start_pct,
               after.stop_pct);
        if (after.start_pct == start && after.stop_pct == stop) {
            printf("RESULT: OK (verified by read-back)\n");
        } else {
            printf("RESULT: MISMATCH (read-back did not match requested values)\n");
            dkn_controller_destroy(controller);
            return 1;
        }
    } else {
        printf("RESULT: UNVERIFIED (could not read back)\n");
        dkn_controller_destroy(controller);
        return 1;
    }

    dkn_controller_destroy(controller);
    return 0;
}

/* A running tray app would write its log and settings again after the cleanup. */
static void close_running_instance(void)
{
    HWND hwnd = FindWindowW(DKN_TRAY_CLASS, NULL);
    DWORD pid = 0;
    HANDLE process;

    if (hwnd == NULL) {
        return;
    }
    (void)GetWindowThreadProcessId(hwnd, &pid);
    process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    (void)PostMessageW(hwnd, WM_CLOSE, 0, 0);
    if (process != NULL) {
        (void)WaitForSingleObject(process, 15000);
        CloseHandle(process);
    }
}

/* Restore the saved limit before removing local state. */
static int run_uninstall(void)
{
    static const WCHAR *const files[] = {L"config.ini", L"activity.log", L"activity.log.1",
                                         L"activity.log.2", L"activity.log.3"};
    DknController *controller;
    WCHAR path[MAX_PATH];
    bool restored;
    size_t i;

    attach_console();
    close_running_instance();
    printf("Don't Kill Me -- restoring original charge limit\n");
    controller = dkn_controller_create();
    restored = controller != NULL && restore_original(controller);
    dkn_controller_destroy(controller);
    printf("Restore: %s\n", restored ? "OK" : "FAILED");
    printf("Logon task removal: %s\n",
           dkn_autostart_set(false) ? "OK" : "not present or failed");
    if (!restored) {
        /* config.ini holds the only copy of the original limit. */
        printf("Kept config.ini and logs so --restore can be retried.\n");
        return 1;
    }
    for (i = 0u; i < sizeof(files) / sizeof(files[0]); ++i) {
        if (dkn_data_path(path, MAX_PATH, files[i])) {
            (void)DeleteFileW(path);
        }
    }
    printf("Removed local config.ini and activity logs\n");
    return 0;
}

static int find_arg(LPWSTR *argv, int argc, const wchar_t *wanted)
{
    int i;

    if (argv == NULL) {
        return -1;
    }
    for (i = 1; i < argc; ++i) {
        if (_wcsicmp(argv[i], wanted) == 0) {
            return i;
        }
    }
    return -1;
}

static bool parse_int(const wchar_t *text, int *out)
{
    wchar_t *end = NULL;
    long value;

    if (text == NULL || text[0] == L'\0') {
        return false;
    }
    value = wcstol(text, &end, 10);
    if (end == text || *end != L'\0' || value < 0 || value > 100) {
        return false;
    }
    *out = (int)value;
    return true;
}

/* Best-effort hardware restore on an unhandled exception. */
static LONG WINAPI crash_filter(EXCEPTION_POINTERS *exception_info)
{
    (void)exception_info;
    if (g_crash_app != NULL && g_crash_app->settings.restore_on_exit) {
        (void)dkn_controller_restore(g_crash_app->controller);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd_line, int show_cmd)
{
    App app;
    MSG msg;
    BOOL result;
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int apply_index;
    int start = 0;
    int stop = 0;

    (void)hPrev;
    (void)cmd_line;
    (void)show_cmd;

    apply_index = find_arg(argv, argc, L"--apply");
    if (apply_index >= 0) {
        bool valid = argc >= apply_index + 3 &&
                     parse_int(argv[apply_index + 1], &start) &&
                     parse_int(argv[apply_index + 2], &stop);
        if (argv != NULL) {
            LocalFree(argv);
        }
        if (!valid) {
            attach_console();
            printf("Usage: DontKillMe.exe --apply <start 50-95> <stop 55-100>\n");
            return 1;
        }
        return run_apply(start, stop);
    }

    {
        int selftest_index = find_arg(argv, argc, L"--selftest");
        if (selftest_index >= 0) {
            wchar_t mode[32] = {0};
            if (argc >= selftest_index + 2 && argv[selftest_index + 1][0] != L'-') {
                (void)wcsncpy(mode, argv[selftest_index + 1], 31);
            }
            if (argv != NULL) {
                LocalFree(argv);
            }
            attach_console();
            return dkn_selftest(mode[0] != L'\0' ? mode : NULL);
        }
    }
    if (find_arg(argv, argc, L"--probe") >= 0) {
        if (argv != NULL) {
            LocalFree(argv);
        }
        return run_probe();
    }
    {
        int autostart_index = find_arg(argv, argc, L"--autostart");
        if (autostart_index >= 0) {
            wchar_t action[32] = {0};
            if (argc >= autostart_index + 2 && argv[autostart_index + 1][0] != L'-') {
                (void)wcsncpy(action, argv[autostart_index + 1], 31);
            }
            if (argv != NULL) {
                LocalFree(argv);
            }
            return run_autostart(action[0] != L'\0' ? action : L"query");
        }
    }
    if (find_arg(argv, argc, L"--restore") >= 0) {
        if (argv != NULL) {
            LocalFree(argv);
        }
        return run_restore();
    }
    if (find_arg(argv, argc, L"--uninstall") >= 0) {
        if (argv != NULL) {
            LocalFree(argv);
        }
        return run_uninstall();
    }
    if (argv != NULL) {
        LocalFree(argv);
    }

    memset(&app, 0, sizeof(app));
    app.hinst = hInst;

    app.single_instance = CreateMutexW(NULL, TRUE, L"DontKillMe.SingleInstance");
    if (app.single_instance != NULL && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(app.single_instance);
        return 0;
    }

    app.controller = dkn_controller_create();
    if (app.controller == NULL) {
        if (app.single_instance != NULL) {
            CloseHandle(app.single_instance);
        }
        return 1;
    }
    g_crash_app = &app;
    (void)SetUnhandledExceptionFilter(crash_filter);

    dkn_settings_load(&app.settings);
    app.last_decision.action = DKN_ACT_NONE;
    app.last_decision.reason = "idle";
    app.last_decision.cap_pct = app.settings.stop_pct;
    if (dkn_settings_migrate_for_backend(&app.settings,
                                         dkn_controller_supported(app.controller))) {
        dkn_settings_save(&app.settings);
    }
    app.autostart_on = dkn_autostart_is_enabled();
    dkn_restore_policy_init(&app.restore_policy, app.settings.global_on);
    dkn_policy_init(&app.policy);
    dkn_stop_write_init(&app.stop_write);
    dkn_log_state_init(&app.log_state);
    dkn_hist_init(&app.hist);
    if (dkn_data_path(app.log_path, MAX_PATH, L"activity.log")) {
        (void)dkn_hist_load(&app.hist, app.log_path);
    } else {
        app.log_path[0] = L'\0';
    }

    if (!dkn_tray_init(hInst, &app)) {
        g_crash_app = NULL;
        dkn_controller_destroy(app.controller);
        if (app.single_instance != NULL) {
            CloseHandle(app.single_instance);
        }
        return 1;
    }

    (void)SetTimer(app.hwnd, DKN_SAMPLE_TIMER_ID, DKN_SAMPLE_PERIOD_MS, NULL);
    dkn_app_refresh(&app);

    while ((result = GetMessageW(&msg, NULL, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    (void)KillTimer(app.hwnd, DKN_SAMPLE_TIMER_ID);
    dkn_app_shutdown(&app);
    g_crash_app = NULL;
    dkn_tray_cleanup(&app);
    dkn_controller_destroy(app.controller);
    if (app.single_instance != NULL) {
        CloseHandle(app.single_instance);
    }
    return result < 0 ? 1 : 0;
}
