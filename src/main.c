#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <shellapi.h>

#include "app.h"
#include "autostart.h"
#include "backends/controller.h"
#include "settings.h"
#include "tray.h"

static DknController *g_crash_controller = NULL;
static bool g_restore_on_exit = false;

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
    (void)freopen("CONOUT$", "w", stdout);
    (void)freopen("CONOUT$", "w", stderr);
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

/* Explicit restore without touching tray settings or local files. */
static int run_restore(void)
{
    DknController *controller;
    DknChargeState state;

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
    printf("Restore: %s\n", dkn_controller_restore(controller) ? "OK" : "FAILED");
    if (dkn_controller_read_state(controller, &state)) {
        printf("After:  mode=%s start=%d%% stop=%d%%\n", state.mode, state.start_pct,
               state.stop_pct);
    }
    dkn_controller_destroy(controller);
    return 0;
}

/* Restore the saved limit before removing local state. */
static int run_uninstall(void)
{
    DknController *controller;
    WCHAR config[MAX_PATH];
    WCHAR log[MAX_PATH];

    attach_console();
    printf("Don't Kill Me -- restoring original charge limit\n");
    controller = dkn_controller_create();
    if (controller != NULL) {
        printf("Restore: %s\n", dkn_controller_restore(controller) ? "OK" : "FAILED");
        dkn_controller_destroy(controller);
    }
    if (dkn_data_path(config, MAX_PATH, L"config.ini")) {
        (void)DeleteFileW(config);
    }
    if (dkn_data_path(log, MAX_PATH, L"activity.log")) {
        (void)DeleteFileW(log);
    }
    printf("Logon task removal: %s\n",
           dkn_autostart_set(false) ? "OK" : "not present or failed");
    printf("Removed local config.ini and activity.log\n");
    return 0;
}

static bool has_flag(const wchar_t *wanted)
{
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool found = false;
    int i;

    if (argv == NULL) {
        return false;
    }
    for (i = 1; i < argc; ++i) {
        if (_wcsicmp(argv[i], wanted) == 0) {
            found = true;
            break;
        }
    }
    LocalFree(argv);
    return found;
}

/* Best-effort hardware restore on an unhandled exception. */
static LONG WINAPI crash_filter(EXCEPTION_POINTERS *exception_info)
{
    (void)exception_info;
    if (g_restore_on_exit && g_crash_controller != NULL) {
        (void)dkn_controller_restore(g_crash_controller);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd_line, int show_cmd)
{
    App app;
    MSG msg;
    BOOL result;

    (void)hPrev;
    (void)cmd_line;
    (void)show_cmd;

    if (has_flag(L"--probe")) {
        return run_probe();
    }
    if (has_flag(L"--restore")) {
        return run_restore();
    }
    if (has_flag(L"--uninstall")) {
        return run_uninstall();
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
    g_crash_controller = app.controller;
    (void)SetUnhandledExceptionFilter(crash_filter);

    dkn_settings_load(&app.settings);
    g_restore_on_exit = app.settings.restore_on_exit;
    dkn_restore_policy_init(&app.restore_policy, app.settings.global_on);
    dkn_policy_init(&app.policy);
    dkn_stop_write_init(&app.stop_write);
    dkn_hist_init(&app.hist);
    app.last_sample_epoch = 0;
    app.have_last_ac = false;
    if (dkn_data_path(app.log_path, MAX_PATH, L"activity.log")) {
        (void)dkn_hist_load(&app.hist, app.log_path);
    } else {
        app.log_path[0] = L'\0';
    }

    if (!dkn_tray_init(hInst, &app)) {
        g_crash_controller = NULL;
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
    /* The BIOS keeps enforcing Custom mode, so leaving it in place is safe. */
    if (dkn_restore_policy_on_exit(app.settings.restore_on_exit)) {
        (void)dkn_controller_restore(app.controller);
    }
    g_crash_controller = NULL;
    dkn_tray_cleanup(&app);
    dkn_controller_destroy(app.controller);
    if (app.single_instance != NULL) {
        CloseHandle(app.single_instance);
    }
    return result < 0 ? 1 : 0;
}
