#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "app.h"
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

    dkn_settings_load(&app.settings);

    if (!dkn_tray_init(hInst, &app)) {
        if (app.single_instance != NULL) {
            CloseHandle(app.single_instance);
        }
        return 1;
    }

    while ((result = GetMessageA(&msg, NULL, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    dkn_tray_cleanup(&app);
    if (app.single_instance != NULL) {
        CloseHandle(app.single_instance);
    }
    return result < 0 ? 1 : 0;
}
