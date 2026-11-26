#include <stdio.h>
#include <wchar.h>
#include <windows.h>
#include <shellapi.h>

#include "tray.h"
#include "app.h"
#include "autostart.h"
#include "settings.h"

#define WM_TRAY_ICON (WM_APP + 1)
#define TRAY_CLASS L"DontKillMe_TrayWindow"
#define TRAY_ID 1u

enum {
    IDM_GLOBAL = 1,
    IDM_STOP_ENABLE = 2,
    IDM_START_ENABLE = 3,
    IDM_AUTOSTOP = 4,
    IDM_AUTOSTART = 5,
    IDM_RESTORE_ON_EXIT = 6,
    IDM_STOP_PCT_FIRST = 10,
    IDM_START_PCT_FIRST = 30,
    IDM_EXIT = 99
};

static const int k_stop_notify[] = {50, 60, 70, 75, 80, 85, 90, 95};
static const int k_start_notify[] = {5, 10, 15, 20, 25, 30};
static const int k_stop_dell[] = {55, 60, 65, 70, 75, 80, 85, 90, 95, 100};
static const int k_start_dell[] = {50, 55, 60, 65, 70, 75, 80, 85, 90, 95};

static void get_presets(App *app, const int **starts, size_t *start_count,
                        const int **stops, size_t *stop_count)
{
    bool dell = dkn_controller_supported(app->controller);

    if (dell) {
        *starts = k_start_dell;
        *start_count = sizeof(k_start_dell) / sizeof(k_start_dell[0]);
        *stops = k_stop_dell;
        *stop_count = sizeof(k_stop_dell) / sizeof(k_stop_dell[0]);
    } else {
        *starts = k_start_notify;
        *start_count = sizeof(k_start_notify) / sizeof(k_start_notify[0]);
        *stops = k_stop_notify;
        *stop_count = sizeof(k_stop_notify) / sizeof(k_stop_notify[0]);
    }
}

static App *g_app = NULL;

static void append_menu(HMENU menu, bool checked, UINT id, const wchar_t *label)
{
    UINT flags = MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuW(menu, flags, id, label);
}

static HMENU make_percent_submenu(const int *values, size_t count, int current, UINT first_id)
{
    HMENU sub = CreatePopupMenu();
    size_t i;

    if (sub == NULL) {
        return NULL;
    }
    for (i = 0u; i < count; ++i) {
        wchar_t label[32];
        (void)_snwprintf(label, 32, L"%d%%", values[i]);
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
    const int *starts = NULL;
    const int *stops = NULL;
    size_t start_count = 0u;
    size_t stop_count = 0u;

    if (menu == NULL) {
        return;
    }

    get_presets(app, &starts, &start_count, &stops, &stop_count);

    append_menu(menu, app->settings.global_on, IDM_GLOBAL, L"Global On/Off");
    AppendMenuW(menu, MF_SEPARATOR, 0u, NULL);
    append_menu(menu, app->settings.stop_enabled, IDM_STOP_ENABLE, L"Level Stop: On/Off");

    stop_sub = make_percent_submenu(stops, stop_count, app->settings.stop_pct,
                                    IDM_STOP_PCT_FIRST);
    if (stop_sub != NULL) {
        AppendMenuW(menu, MF_POPUP | MF_STRING, (UINT_PTR)stop_sub, L"Level Stop percent");
    }

    append_menu(menu, app->settings.start_enabled, IDM_START_ENABLE, L"Level Start: On/Off");
    start_sub = make_percent_submenu(starts, start_count, app->settings.start_pct,
                                     IDM_START_PCT_FIRST);
    if (start_sub != NULL) {
        AppendMenuW(menu, MF_POPUP | MF_STRING, (UINT_PTR)start_sub, L"Level Start percent");
    }

    append_menu(menu, app->settings.autostop_on, IDM_AUTOSTOP, L"Auto Stop: On/Off");
    append_menu(menu, dkn_autostart_is_enabled(), IDM_AUTOSTART, L"Start with Windows");
    append_menu(menu, app->settings.restore_on_exit, IDM_RESTORE_ON_EXIT,
                L"Restore BIOS limit on exit");
    AppendMenuW(menu, MF_SEPARATOR, 0u, NULL);
    append_menu(menu, false, IDM_EXIT, L"Exit");

    if (GetCursorPos(&pt)) {
        SetForegroundWindow(hwnd);
        TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
        /* Standard workaround: a posted null message lets the menu close. */
        PostMessageW(hwnd, WM_NULL, 0, 0);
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
            const int *starts = NULL;
            const int *stops = NULL;
            size_t start_count = 0u;
            size_t stop_count = 0u;

            get_presets(app, &starts, &start_count, &stops, &stop_count);

            if (id >= IDM_STOP_PCT_FIRST && id < IDM_STOP_PCT_FIRST + (UINT)stop_count) {
                app->settings.stop_pct = stops[id - IDM_STOP_PCT_FIRST];
                dkn_settings_normalize(&app->settings);
                dkn_settings_save(&app->settings);
                dkn_tray_update_tip(app);
                dkn_app_refresh(app);
                break;
            }
            if (id >= IDM_START_PCT_FIRST && id < IDM_START_PCT_FIRST + (UINT)start_count) {
                app->settings.start_pct = starts[id - IDM_START_PCT_FIRST];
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
            case IDM_AUTOSTART:
                if (!dkn_autostart_set(!dkn_autostart_is_enabled())) {
                    dkn_tray_balloon(app, L"Start with Windows failed",
                                     L"Could not create or delete the logon task.");
                }
                break;
            case IDM_RESTORE_ON_EXIT:
                app->settings.restore_on_exit = !app->settings.restore_on_exit;
                dkn_settings_save(&app->settings);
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
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return 0;
}

bool dkn_tray_init(void *hinst, struct App *app)
{
    HINSTANCE instance = (HINSTANCE)hinst;
    WNDCLASSEXW wc;
    HWND hwnd;

    g_app = app;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = tray_wnd_proc;
    wc.hInstance = instance;
    wc.lpszClassName = TRAY_CLASS;
    if (RegisterClassExW(&wc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    /* A hidden top-level window (not HWND_MESSAGE) receives power broadcasts. */
    hwnd = CreateWindowExW(0, TRAY_CLASS, L"Don't Kill Me", 0, 0, 0, 0, 0, NULL,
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
    /* IDI_APPLICATION is a resource ordinal, not a string. */
    app->nid.hIcon = LoadIconW(NULL, (LPCWSTR)(ULONG_PTR)32512);
    (void)_snwprintf(app->nid.szTip, 128, L"Don't Kill Me");

    if (!Shell_NotifyIconW(NIM_ADD, &app->nid)) {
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
        Shell_NotifyIconW(NIM_DELETE, &app->nid);
        DestroyWindow(app->hwnd);
        app->hwnd = NULL;
    }
    g_app = NULL;
}

void dkn_tray_update_tip(struct App *app)
{
    wchar_t battery_text[32];

    if (app == NULL || app->hwnd == NULL) {
        return;
    }

    if (!app->have_battery) {
        (void)_snwprintf(battery_text, 32, L"unknown");
    } else {
        (void)_snwprintf(battery_text, 32, L"%d%% (%s)", app->battery.percent,
                         app->battery.ac ? L"AC" : L"Battery");
    }

    (void)_snwprintf(app->nid.szTip, 128,
                     L"Don't Kill Me\nGlobal:%s Stop:%s %d%%\nStart:%s %d%% Auto:%s\n"
                     L"Battery:%s\nBackend:%S",
                     app->settings.global_on ? L"On" : L"Off",
                     app->settings.stop_enabled ? L"On" : L"Off", app->settings.stop_pct,
                     app->settings.start_enabled ? L"On" : L"Off", app->settings.start_pct,
                     app->settings.autostop_on ? L"On" : L"Off", battery_text,
                     dkn_controller_name(app->controller));
    app->nid.uFlags = NIF_TIP;
    (void)Shell_NotifyIconW(NIM_MODIFY, &app->nid);
    app->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}

void dkn_tray_balloon(struct App *app, const wchar_t *title, const wchar_t *text)
{
    if (app == NULL || app->hwnd == NULL) {
        return;
    }
    (void)_snwprintf(app->nid.szInfoTitle, 64, L"%s", title);
    (void)_snwprintf(app->nid.szInfo, 256, L"%s", text);
    app->nid.dwInfoFlags = NIIF_INFO;
    app->nid.uFlags = NIF_INFO;
    (void)Shell_NotifyIconW(NIM_MODIFY, &app->nid);
    app->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}
