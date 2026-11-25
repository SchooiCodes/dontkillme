#ifndef DKN_APP_H
#define DKN_APP_H

#include <windows.h>
#include <shellapi.h>

#include "autostop.h"
#include "backends/controller.h"
#include "battery.h"
#include "model.h"
#include "policy.h"
#include "restore_policy.h"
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
    DknHist hist;
    WCHAR log_path[MAX_PATH];
    time_t last_sample_epoch;
    bool last_ac;
    bool have_last_ac;
    bool hardware_failed;
} App;

#define DKN_SAMPLE_TIMER_ID 1u
#define DKN_SAMPLE_PERIOD_MS 60000u

/* Sample battery, run policy, apply hardware action and refresh the tray. */
void dkn_app_refresh(struct App *app);

#endif /* DKN_APP_H */
