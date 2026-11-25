#include <windows.h>

#include "app.h"
#include "policy.h"
#include "settings.h"
#include "tray.h"

static void apply_decision(App *app, DknDecision d)
{
    if (d.action == DKN_ACT_RESTORE || d.action == DKN_ACT_ALLOW) {
        if (!dkn_controller_charge_enabled(app->controller)) {
            (void)dkn_controller_set_charge_enabled(app->controller, true);
        }
    } else if (d.action == DKN_ACT_INHIBIT) {
        (void)dkn_controller_set_charge_enabled(app->controller, false);
    }

    /* The notify-only backend cannot change hardware, so it instructs the user. */
    if (!dkn_controller_supported(app->controller)) {
        if (d.notify_unplug) {
            dkn_tray_balloon(app, "Unplug now",
                             "Charge reached the stop level. Unplug to protect the battery.");
        } else if (d.notify_plug) {
            dkn_tray_balloon(app, "Plug back in",
                             "Charge dropped to the resume level. Reconnect AC power.");
        }
    }
}

void dkn_app_refresh(App *app)
{
    DknPrediction pred;
    DknDecision d;

    /* Auto Stop is wired in a later milestone; until then no prediction is available. */
    pred.ready = false;
    pred.unplug_within_2h = false;

    if (!dkn_battery_read(&app->battery)) {
        app->battery.valid = false;
        app->battery.ac = false;
        app->battery.percent = 0;
    }
    dkn_time_now(&app->now);

    d = dkn_policy_eval(&app->policy, &app->settings, &app->battery, &pred);
    apply_decision(app, d);
    dkn_tray_update_tip(app);
}
