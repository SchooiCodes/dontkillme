#include <stdio.h>
#include <wchar.h>
#include <windows.h>
#include <shellapi.h>

#include "tray.h"
#include "app.h"
#include "autostart.h"
#include "settings.h"
#include "thresholds.h"

#define WM_TRAY_ICON (WM_APP + 1)
#define TRAY_ID 1u
#define ICON_ON 1  /* resource ids in app.rc */
#define ICON_OFF 2

enum {
    IDM_GLOBAL = 1,
    IDM_STOP_OFF = 2,
    IDM_START_OFF = 3,
    IDM_AUTOSTOP = 4,
    IDM_AUTOSTART = 5,
    IDM_RESTORE_ON_EXIT = 6,
    IDM_STOP_PCT_FIRST = 10,
    IDM_START_PCT_FIRST = 30,
    IDM_EXIT = 99
};

static const int k_stop_notify[] = {50, 60, 70, 75, 80, 85, 90, 95};
static const int k_start_notify[] = {10, 20, 30, 40, 50, 60, 70, 80};
static const int k_stop_dell[] = {55, 60, 65, 70, 75, 80, 85, 90, 95};
static const int k_start_dell[] = {50, 55, 60, 65, 70, 75, 80, 85, 90};

static UINT g_taskbar_created = 0u;
static HICON g_icon_on = NULL;
static HICON g_icon_off = NULL;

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

/* "Level Stop: 85%" opening a list of "Off" plus percentages up to max_value. */
static void append_level_menu(HMENU menu, const wchar_t *name, bool enabled, int current,
                              UINT off_id, UINT first_id, const int *values, size_t count,
                              int max_value)
{
    HMENU sub = CreatePopupMenu();
    wchar_t label[64];
    size_t i;

    if (sub == NULL) {
        return;
    }
    append_menu(sub, !enabled, off_id, L"Off");
    AppendMenuW(sub, MF_SEPARATOR, 0u, NULL);
    for (i = 0u; i < count; ++i) {
        UINT flags = MF_STRING;
        if (enabled && values[i] == current) {
            flags |= MF_CHECKED;
        }
        if (values[i] > max_value) {
            flags |= MF_GRAYED;
        }
        (void)_snwprintf(label, 64, L"%d%%", values[i]);
        AppendMenuW(sub, flags, first_id + (UINT)i, label);
    }
    if (enabled) {
        (void)_snwprintf(label, 64, L"%ls: %d%%", name, current);
    } else {
        (void)_snwprintf(label, 64, L"%ls: Off", name);
    }
    AppendMenuW(menu, MF_POPUP | MF_STRING, (UINT_PTR)sub, label);
}

static void show_context_menu(HWND hwnd, App *app)
{
    POINT pt;
    HMENU menu = CreatePopupMenu();
    const DknSettings *s = &app->settings;
    const int *starts = NULL;
    const int *stops = NULL;
    size_t start_count = 0u;
    size_t stop_count = 0u;
    bool dell = dkn_controller_supported(app->controller);

    if (menu == NULL) {
        return;
    }

    get_presets(app, &starts, &start_count, &stops, &stop_count);

    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0u, app->nid.szTip);
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0u,
                dell ? L"Dell BIOS control" : L"Notifications only");
    AppendMenuW(menu, MF_SEPARATOR, 0u, NULL);
    append_menu(menu, s->global_on, IDM_GLOBAL, L"Protection on");
    append_level_menu(menu, L"Level Stop", s->stop_enabled, s->stop_pct, IDM_STOP_OFF,
                      IDM_STOP_PCT_FIRST, stops, stop_count, 100);
    append_level_menu(menu, L"Level Start", s->start_enabled, s->start_pct, IDM_START_OFF,
                      IDM_START_PCT_FIRST, starts, start_count,
                      s->stop_pct - (dell ? DELL_MIN_GAP : 1));
    append_menu(menu, s->autostop_on, IDM_AUTOSTOP, L"Auto Stop (learn when I unplug)");
    AppendMenuW(menu, MF_SEPARATOR, 0u, NULL);
    append_menu(menu, app->autostart_on, IDM_AUTOSTART, L"Start with Windows");
    append_menu(menu, s->restore_on_exit, IDM_RESTORE_ON_EXIT, L"Restore BIOS limit on exit");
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

static void settings_changed(App *app)
{
    dkn_settings_normalize(&app->settings);
    /* Lowering the stop drags the start along, so both stay valid for the BIOS. */
    (void)dkn_settings_migrate_for_backend(&app->settings,
                                           dkn_controller_supported(app->controller));
    dkn_settings_save(&app->settings);
    dkn_app_refresh(app);
    if (app->write_deferred) {
        dkn_tray_balloon(app, L"Saved, not applied yet",
                         L"The daily limit of BIOS writes is reached. "
                         L"The new limit will be applied tomorrow.");
    }
}

static void handle_command(App *app, UINT id)
{
    DknSettings *s = &app->settings;
    const int *starts = NULL;
    const int *stops = NULL;
    size_t start_count = 0u;
    size_t stop_count = 0u;

    get_presets(app, &starts, &start_count, &stops, &stop_count);

    /* Picking a percentage also switches the level on. */
    if (id >= IDM_STOP_PCT_FIRST && id < IDM_STOP_PCT_FIRST + (UINT)stop_count) {
        s->stop_pct = stops[id - IDM_STOP_PCT_FIRST];
        s->stop_enabled = true;
    } else if (id >= IDM_START_PCT_FIRST && id < IDM_START_PCT_FIRST + (UINT)start_count) {
        s->start_pct = starts[id - IDM_START_PCT_FIRST];
        s->start_enabled = true;
    } else {
        switch (id) {
        case IDM_GLOBAL: s->global_on = !s->global_on; break;
        case IDM_STOP_OFF: s->stop_enabled = false; break;
        case IDM_START_OFF: s->start_enabled = false; break;
        case IDM_AUTOSTOP: s->autostop_on = !s->autostop_on; break;
        case IDM_RESTORE_ON_EXIT: s->restore_on_exit = !s->restore_on_exit; break;
        case IDM_AUTOSTART:
            if (dkn_autostart_set(!app->autostart_on)) {
                app->autostart_on = !app->autostart_on;
            } else {
                dkn_tray_balloon(app, L"Start with Windows failed",
                                 L"Could not create or delete the logon task.");
                app->autostart_on = dkn_autostart_is_enabled();
            }
            return;
        case IDM_EXIT: PostQuitMessage(0); return;
        default: return;
        }
    }
    settings_changed(app);
}

static LRESULT CALLBACK tray_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    App *app = g_app;

    if (app == NULL) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    /* Explorer (re)started: every tray icon has to be added again. */
    if (msg == g_taskbar_created && msg != 0u) {
        (void)Shell_NotifyIconW(NIM_ADD, &app->nid);
        return 0;
    }

    switch (msg) {
    case WM_TRAY_ICON:
        if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_LBUTTONUP) {
            show_context_menu(hwnd, app);
        }
        return 0;

    case WM_COMMAND:
        handle_command(app, LOWORD(wp));
        return 0;

    case WM_TIMER:
        if (wp == (WPARAM)DKN_SAMPLE_TIMER_ID) {
            dkn_app_refresh(app);
        }
        return 0;

    case WM_POWERBROADCAST:
        /* PBT_APMRESUMESUSPEND only follows this one; handling both logs twice. */
        if (wp == PBT_APMRESUMEAUTOMATIC) {
            dkn_app_log_marker(app, "RESUME");
            dkn_app_refresh(app);
        } else if (wp == PBT_APMPOWERSTATUSCHANGE) {
            dkn_app_refresh(app);
        }
        return TRUE;

    case WM_ENDSESSION:
        /* The process is killed after this returns, so main never gets to clean up. */
        if (wp) {
            dkn_app_shutdown(app);
        }
        return 0;

    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

static HICON load_icon(HINSTANCE instance, int id)
{
    HICON icon = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(id), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                   LR_DEFAULTCOLOR);

    /* IDI_APPLICATION is a resource ordinal, not a string. */
    return icon != NULL ? icon : LoadIconW(NULL, (LPCWSTR)(ULONG_PTR)32512);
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
    wc.lpszClassName = DKN_TRAY_CLASS;
    if (RegisterClassExW(&wc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    /* A hidden top-level window (not HWND_MESSAGE) receives power broadcasts. */
    hwnd = CreateWindowExW(0, DKN_TRAY_CLASS, L"Don't Kill Me", 0, 0, 0, 0, 0, NULL,
                           NULL, instance, NULL);
    if (hwnd == NULL) {
        return false;
    }
    app->hwnd = hwnd;

    /* This process is elevated; UIPI would drop Explorer's broadcast otherwise. */
    g_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    (void)ChangeWindowMessageFilter(g_taskbar_created, MSGFLT_ADD);
    g_icon_on = load_icon(instance, ICON_ON);
    g_icon_off = load_icon(instance, ICON_OFF);

    memset(&app->nid, 0, sizeof(app->nid));
    app->nid.cbSize = sizeof(app->nid);
    app->nid.hWnd = hwnd;
    app->nid.uID = TRAY_ID;
    app->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    app->nid.uCallbackMessage = WM_TRAY_ICON;
    app->nid.hIcon = g_icon_on;
    (void)_snwprintf(app->nid.szTip, 128, L"Don't Kill Me");

    /* Fails when the logon task beats Explorer; update_tip and TaskbarCreated retry. */
    (void)Shell_NotifyIconW(NIM_ADD, &app->nid);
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
    DknSnapshot snap;
    wchar_t tip[128];

    if (app == NULL || app->hwnd == NULL) {
        return;
    }

    dkn_app_snapshot(app, &snap);
    dkn_tooltip_format(tip, 128u, &snap);
    (void)wcsncpy(app->nid.szTip, tip, 127u);
    app->nid.szTip[127] = L'\0';
    app->nid.hIcon = app->settings.global_on ? g_icon_on : g_icon_off;
    if (!Shell_NotifyIconW(NIM_MODIFY, &app->nid)) {
        (void)Shell_NotifyIconW(NIM_ADD, &app->nid);
    }
}

void dkn_tray_balloon(struct App *app, const wchar_t *title, const wchar_t *text)
{
    if (app == NULL || app->hwnd == NULL) {
        return;
    }
    (void)_snwprintf(app->nid.szInfoTitle, 64, L"%s", title);
    app->nid.szInfoTitle[63] = L'\0';
    (void)_snwprintf(app->nid.szInfo, 256, L"%s", text);
    app->nid.szInfo[255] = L'\0';
    app->nid.dwInfoFlags = NIIF_INFO;
    app->nid.uFlags = NIF_INFO;
    (void)Shell_NotifyIconW(NIM_MODIFY, &app->nid);
    app->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}
