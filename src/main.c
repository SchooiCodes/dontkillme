#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <shellapi.h>

#include "app.h"
#include "backends/controller.h"
#include "settings.h"
#include "tray.h"

static void attach_console(void)
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;

    /* Already attached to a console, or stdout redirected (pipe/file): leave it alone. */
    if (output != INVALID_HANDLE_VALUE &&
        (GetConsoleMode(output, &mode) || GetFileType(output) == FILE_TYPE_PIPE)) {
        return;
    }
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
        (void)AllocConsole();
    }
    (void)freopen("CONOUT$", "w", stdout);
    (void)freopen("CONERR$", "w", stderr);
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

    memset(&app, 0, sizeof(app));
    app.hinst = hInst;

    app.single_instance = CreateMutexA(NULL, TRUE, "DontKillMe.SingleInstance");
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

    dkn_settings_load(&app.settings);
    dkn_policy_init(&app.policy);
    dkn_hist_init(&app.hist);
    app.last_sample_epoch = 0;
    app.have_last_ac = false;
    if (dkn_data_path(app.log_path, MAX_PATH, L"activity.log")) {
        (void)dkn_hist_load(&app.hist, app.log_path);
    } else {
        app.log_path[0] = L'\0';
    }

    if (!dkn_tray_init(hInst, &app)) {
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
    /* Always leave the battery in its normal charging state on exit. */
    (void)dkn_controller_set_charge_enabled(app.controller, true);
    dkn_tray_cleanup(&app);
    dkn_controller_destroy(app.controller);
    if (app.single_instance != NULL) {
        CloseHandle(app.single_instance);
    }
    return result < 0 ? 1 : 0;
}
