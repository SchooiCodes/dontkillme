#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "app.h"
#include "backends/controller.h"
#include "settings.h"
#include "tray.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd_line, int show_cmd)
{
    App app;
    MSG msg;
    BOOL result;

    (void)hPrev;
    (void)cmd_line;
    (void)show_cmd;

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
    if (dkn_data_path(app.log_path, sizeof(app.log_path), "activity.log")) {
        (void)dkn_hist_load(&app.hist, app.log_path);
    } else {
        app.log_path[0] = '\0';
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

    while ((result = GetMessageA(&msg, NULL, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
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
