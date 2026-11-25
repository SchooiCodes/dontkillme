#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>

#include "tray.h"
#include "app.h"
#include "settings.h"

#define WM_TRAY_ICON (WM_APP + 1)
#define TRAY_CLASS "DontKillMe_TrayWindow"
#define TRAY_ID 1u

enum {
    IDM_GLOBAL = 1,
    IDM_EXIT = 99
};

static App *g_app = NULL;

static void append_menu(HMENU menu, bool checked, UINT id, const char *label)
{
    UINT flags = MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuA(menu, flags, id, label);
}

static LRESULT CALLBACK tray_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    App *app = g_app;

    switch (msg) {
    case WM_TRAY_ICON:
        if (LOWORD(lp) == WM_RBUTTONUP && app != NULL) {
            POINT pt;
            HMENU menu = CreatePopupMenu();
            if (menu == NULL) {
                break;
            }
            append_menu(menu, app->settings.global_on, IDM_GLOBAL, "Global On/Off");
            AppendMenuA(menu, MF_SEPARATOR, 0, NULL);
            append_menu(menu, false, IDM_EXIT, "Exit");

            if (GetCursorPos(&pt)) {
                SetForegroundWindow(hwnd);
                TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
                /* Standard workaround: a posted null message lets the menu close. */
                PostMessageA(hwnd, WM_NULL, 0, 0);
            }
            DestroyMenu(menu);
        }
        break;

    case WM_COMMAND:
        if (app != NULL) {
            switch (LOWORD(wp)) {
            case IDM_GLOBAL:
                app->settings.global_on = !app->settings.global_on;
                dkn_settings_save(&app->settings);
                dkn_tray_update_tip(app);
                break;
            case IDM_EXIT:
                PostQuitMessage(0);
                break;
            default:
                break;
            }
        }
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProcA(hwnd, msg, wp, lp);
    }
    return 0;
}

bool dkn_tray_init(void *hinst, struct App *app)
{
    HINSTANCE instance = (HINSTANCE)hinst;
    WNDCLASSEXA wc;
    HWND hwnd;

    g_app = app;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = tray_wnd_proc;
    wc.hInstance = instance;
    wc.lpszClassName = TRAY_CLASS;
    if (RegisterClassExA(&wc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    hwnd = CreateWindowExA(0, TRAY_CLASS, "Don't Kill Me", 0, 0, 0, 0, 0, HWND_MESSAGE,
                           NULL, instance, NULL);
    if (hwnd == NULL) {
        return false;
    }
    app->hwnd = hwnd;

    memset(&app->nid, 0, sizeof(app->nid));
    app->nid.cbSize = sizeof(app->nid);
    app->nid.hWnd = hwnd;
    app->nid.uID = TRAY_ID;
    app->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    app->nid.uCallbackMessage = WM_TRAY_ICON;
    app->nid.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    (void)snprintf(app->nid.szTip, sizeof(app->nid.szTip), "Don't Kill Me");

    if (!Shell_NotifyIconA(NIM_ADD, &app->nid)) {
        DestroyWindow(hwnd);
        app->hwnd = NULL;
        return false;
    }
    dkn_tray_update_tip(app);
    return true;
}

void dkn_tray_cleanup(struct App *app)
{
    if (app == NULL) {
        return;
    }
    if (app->hwnd != NULL) {
        Shell_NotifyIconA(NIM_DELETE, &app->nid);
        DestroyWindow(app->hwnd);
        app->hwnd = NULL;
    }
    g_app = NULL;
}

void dkn_tray_update_tip(struct App *app)
{
    if (app == NULL || app->hwnd == NULL) {
        return;
    }
    (void)snprintf(app->nid.szTip, sizeof(app->nid.szTip),
                   "Don't Kill Me\nGlobal: %s", app->settings.global_on ? "On" : "Off");
    app->nid.uFlags = NIF_TIP;
    (void)Shell_NotifyIconA(NIM_MODIFY, &app->nid);
    app->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}

void dkn_tray_balloon(struct App *app, const char *title, const char *text)
{
    if (app == NULL || app->hwnd == NULL) {
        return;
    }
    (void)snprintf(app->nid.szInfoTitle, sizeof(app->nid.szInfoTitle), "%s", title);
    (void)snprintf(app->nid.szInfo, sizeof(app->nid.szInfo), "%s", text);
    app->nid.dwInfoFlags = NIIF_INFO;
    app->nid.uFlags = NIF_INFO;
    (void)Shell_NotifyIconA(NIM_MODIFY, &app->nid);
    app->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}
