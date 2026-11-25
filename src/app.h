#ifndef DKN_APP_H
#define DKN_APP_H

#include <windows.h>
#include <shellapi.h>

#include "backends/controller.h"
#include "battery.h"
#include "model.h"
#include "policy.h"

typedef struct App {
    HINSTANCE hinst;
    HWND hwnd;
    NOTIFYICONDATA nid;
    HANDLE single_instance;
    DknSettings settings;
    DknBattery battery;
    DknTime now;
    DknPolicy policy;
    DknController *controller;
    bool have_battery;
} App;

#define DKN_SAMPLE_TIMER_ID 1u
#define DKN_SAMPLE_PERIOD_MS 60000u

/* Sample battery, run policy, apply hardware action and refresh the tray. */
void dkn_app_refresh(struct App *app);

#endif /* DKN_APP_H */
