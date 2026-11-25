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
    IDM_STOP_ENABLE = 2,
    IDM_START_ENABLE = 3,
    IDM_AUTOSTOP = 4,
    IDM_STOP_PCT_FIRST = 10,
    IDM_START_PCT_FIRST = 30,
    IDM_EXIT = 99
};

static const int k_stop_presets[] = {50, 60, 70, 75, 80, 85, 90, 95};
static const int k_start_presets[] = {5, 10, 15, 20, 25, 30};

static App *g_app = NULL;

static void append_menu(HMENU menu, bool checked, UINT id, const char *label)
{
    UINT flags = MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuA(menu, flags, id, label);
}

static HMENU make_percent_submenu(const int *values, size_t count, int current, UINT first_id)
{
    HMENU sub = CreatePopupMenu();
    size_t i;

    if (sub == NULL) {
        return NULL;
    }
    for (i = 0u; i < count; ++i) {
        char label[32];
        (void)snprintf(label, sizeof(label), "%d%%", values[i]);
        append_menu(sub, values[i] == current, first_id + (UINT)i, label);
    }
    return sub;
}

static void show_context_menu(HWND hwnd, App *app)
{
    POINT pt;
    HMENU menu = CreatePopupMenu();
    HMENU stop_sub;
    HMENU start_sub;

    if (menu == NULL) {
        return;
    }

    append_menu(menu, app->settings.global_on, IDM_GLOBAL, "Global On/Off");
    AppendMenuA(menu, MF_SEPARATOR, 0u, NULL);
    append_menu(menu, app->settings.stop_enabled, IDM_STOP_ENABLE, "Level Stop: On/Off");

    stop_sub = make_percent_submenu(k_stop_presets,
                                    sizeof(k_stop_presets) / sizeof(k_stop_presets[0]),
                                    app->settings.stop_pct, IDM_STOP_PCT_FIRST);
    if (stop_sub != NULL) {
        AppendMenuA(menu, MF_POPUP | MF_STRING, (UINT_PTR)stop_sub, "Level Stop percent");
    }

    append_menu(menu, app->settings.start_enabled, IDM_START_ENABLE, "Level Start: On/Off");
    start_sub = make_percent_submenu(k_start_presets,
                                     sizeof(k_start_presets) / sizeof(k_start_presets[0]),
                                     app->settings.start_pct, IDM_START_PCT_FIRST);
    if (start_sub != NULL) {
        AppendMenuA(menu, MF_POPUP | MF_STRING, (UINT_PTR)start_sub, "Level Start percent");
    }

    append_menu(menu, app->settings.autostop_on, IDM_AUTOSTOP, "Auto Stop: On/Off");
    AppendMenuA(menu, MF_SEPARATOR, 0u, NULL);
    append_menu(menu, false, IDM_EXIT, "Exit");

    if (GetCursorPos(&pt)) {
        SetForegroundWindow(hwnd);
        TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
        /* Standard workaround: a posted null message lets the menu close. */
        PostMessageA(hwnd, WM_NULL, 0, 0);
    }
    DestroyMenu(menu);
}

static LRESULT CALLBACK tray_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    App *app = g_app;

    switch (msg) {
    case WM_TRAY_ICON:
        if (LOWORD(lp) == WM_RBUTTONUP && app != NULL) {
            show_context_menu(hwnd, app);
        }
        break;

    case WM_COMMAND:
        if (app != NULL) {
            UINT id = LOWORD(wp);
            size_t stop_count = sizeof(k_stop_presets) / sizeof(k_stop_presets[0]);
            size_t start_count = sizeof(k_start_presets) / sizeof(k_start_presets[0]);

            if (id >= IDM_STOP_PCT_FIRST && id < IDM_STOP_PCT_FIRST + (UINT)stop_count) {
                app->settings.stop_pct = k_stop_presets[id - IDM_STOP_PCT_FIRST];
                dkn_settings_normalize(&app->settings);
                dkn_settings_save(&app->settings);
                dkn_tray_update_tip(app);
                dkn_app_refresh(app);
                break;
            }
            if (id >= IDM_START_PCT_FIRST && id < IDM_START_PCT_FIRST + (UINT)start_count) {
                app->settings.start_pct = k_start_presets[id - IDM_START_PCT_FIRST];
                dkn_settings_normalize(&app->settings);
                dkn_settings_save(&app->settings);
                dkn_tray_update_tip(app);
                dkn_app_refresh(app);
                break;
            }

            switch (id) {
            case IDM_GLOBAL:
                app->settings.global_on = !app->settings.global_on;
                dkn_settings_save(&app->settings);
                dkn_tray_update_tip(app);
                dkn_app_refresh(app);
                break;
            case IDM_STOP_ENABLE:
                app->settings.stop_enabled = !app->settings.stop_enabled;
                dkn_settings_save(&app->settings);
                dkn_tray_update_tip(app);
                dkn_app_refresh(app);
                break;
            case IDM_START_ENABLE:
                app->settings.start_enabled = !app->settings.start_enabled;
                dkn_settings_save(&app->settings);
                dkn_tray_update_tip(app);
                dkn_app_refresh(app);
                break;
            case IDM_AUTOSTOP:
                app->settings.autostop_on = !app->settings.autostop_on;
                dkn_settings_save(&app->settings);
                dkn_tray_update_tip(app);
                dkn_app_refresh(app);
                break;
            case IDM_EXIT:
                PostQuitMessage(0);
                break;
            default:
                break;
            }
        }
        break;

    case WM_TIMER:
        if (wp == (WPARAM)DKN_SAMPLE_TIMER_ID && app != NULL) {
            dkn_app_refresh(app);
        }
        break;

    case WM_POWERBROADCAST:
        if (wp == PBT_APMPOWERSTATUSCHANGE && app != NULL) {
            dkn_app_refresh(app);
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

    /* A hidden top-level window (not HWND_MESSAGE) receives power broadcasts. */
    hwnd = CreateWindowExA(0, TRAY_CLASS, "Don't Kill Me", 0, 0, 0, 0, 0, NULL,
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
    const char *ac_text;
    char battery_text[32];

    if (app == NULL || app->hwnd == NULL) {
        return;
    }

    if (!app->have_battery) {
        (void)snprintf(battery_text, sizeof(battery_text), "unknown");
    } else {
        (void)snprintf(battery_text, sizeof(battery_text), "%d%% (%s)", app->battery.percent,
                       app->battery.ac ? "AC" : "Battery");
    }
    ac_text = battery_text;

    (void)snprintf(app->nid.szTip, sizeof(app->nid.szTip),
                   "Don't Kill Me\nGlobal:%s Stop:%s %d%%\nStart:%s %d%% Auto:%s\n"
                   "Battery:%s\nBackend:%s",
                   app->settings.global_on ? "On" : "Off",
                   app->settings.stop_enabled ? "On" : "Off", app->settings.stop_pct,
                   app->settings.start_enabled ? "On" : "Off", app->settings.start_pct,
                   app->settings.autostop_on ? "On" : "Off", ac_text,
                   dkn_controller_name(app->controller));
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
