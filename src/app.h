#ifndef DKN_APP_H
#define DKN_APP_H

#include <windows.h>
#include <shellapi.h>

#include "autostop.h"
#include "backends/controller.h"
#include "battery.h"
#include "log_policy.h"
#include "model.h"
#include "policy.h"
#include "restore_policy.h"
#include "snapshot.h"
#include "write_policy.h"

typedef struct App {
    HINSTANCE hinst;
    HWND hwnd;
    NOTIFYICONDATAW nid;
    HANDLE single_instance;
    DknSettings settings;
    DknBattery battery;
    DknTime now;
    DknPolicy policy;
    DknRestorePolicy restore_policy;
    DknStopWritePolicy stop_write;
    DknController *controller;
    bool have_battery;
    DknDecision last_decision;
    DknLogState log_state;
    bool logged_startup;
    bool have_last_write;
    bool last_write_ok;
    DknTime last_write_time;
    DknHist hist;
    WCHAR log_path[MAX_PATH];
    bool write_deferred; /* a wanted BIOS write is waiting for tomorrow's budget */
    bool autostart_on;   /* cached: asking schtasks on every click is slow */
    bool shut_down;
} App;

#define DKN_SAMPLE_TIMER_ID 1u
#define DKN_SAMPLE_PERIOD_MS 60000u

/* Sample battery, run policy, apply hardware action and refresh the tray. */
void dkn_app_refresh(struct App *app);

/* Copy current app state for the tooltip or a future UI. */
void dkn_app_snapshot(const struct App *app, DknSnapshot *out);

/* Append an explicit lifecycle marker (STARTUP/SHUTDOWN/RESUME) to the log. */
void dkn_app_log_marker(struct App *app, const char *event);

/* Exit path, also used when Windows ends the session. Runs once. */
void dkn_app_shutdown(struct App *app);

#endif /* DKN_APP_H */
