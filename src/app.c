#include <string.h>
#include <windows.h>

#include "app.h"
#include "policy.h"
#include "settings.h"
#include "tray.h"

static void apply_decision(App *app, DknDecision d)
{
    /* DKN_ACT_RESTORE is applied once by the restore policy in dkn_app_refresh. */
    /* With real hardware the BIOS enforces the written thresholds itself. */

    /* The notify-only backend cannot change hardware, so it instructs the user. */
    if (!dkn_controller_supported(app->controller)) {
        if (d.action == DKN_ACT_INHIBIT) {
            (void)dkn_controller_set_charge_enabled(app->controller, false);
        } else if (d.action == DKN_ACT_ALLOW &&
                   !dkn_controller_charge_enabled(app->controller)) {
            (void)dkn_controller_set_charge_enabled(app->controller, true);
        }

        if (d.notify_unplug) {
            dkn_tray_balloon(app, L"Unplug now",
                             L"Charge reached the stop level. Unplug to protect the battery.");
        } else if (d.notify_plug) {
            dkn_tray_balloon(app, L"Plug back in",
                             L"Charge dropped to the resume level. Reconnect AC power.");
        }
    }
}

static void log_usage(App *app)
{
    time_t now_epoch = dkn_time_epoch(&app->now);

    /* The 60 s timer drives samples; power broadcasts must not inflate the log. */
    if (app->last_sample_epoch == 0 || now_epoch - app->last_sample_epoch >= 60) {
        if (app->log_path[0] != L'\0') {
            (void)dkn_autostop_log(app->log_path, &app->now, app->battery.percent,
                                   app->battery.ac, "SAMPLE");
        }
        app->last_sample_epoch = now_epoch;
    }

    if (app->have_last_ac && app->battery.ac != app->last_ac) {
        const char *event = app->battery.ac ? "PLUG" : "UNPLUG";
        if (app->log_path[0] != L'\0') {
            (void)dkn_autostop_log(app->log_path, &app->now, app->battery.percent,
                                   app->battery.ac, event);
        }
        if (!app->battery.ac) {
            dkn_hist_add_unplug(&app->hist, &app->now);
        }
    }

    if (app->battery.valid) {
        app->last_ac = app->battery.ac;
        app->have_last_ac = true;
    }
}

void dkn_app_refresh(App *app)
{
    DknPrediction pred;
    DknDecision d;
    bool restored;

    restored = dkn_restore_policy_should_restore(&app->restore_policy, app->settings.global_on,
                                                 false);
    if (restored) {
        (void)dkn_controller_restore(app->controller);
    }
    if (!app->settings.global_on) {
        return; /* Global Off: no writes, no notifications, no sampling actions. */
    }

    if (!dkn_battery_read(&app->battery)) {
        app->battery.valid = false;
        app->battery.ac = false;
        app->battery.percent = 0;
    }
    dkn_time_now(&app->now);
    log_usage(app);

    pred.ready = false;
    pred.unplug_within_2h = false;
    if (app->settings.autostop_on) {
        (void)dkn_autostop_predict(&app->hist, &app->now, &pred);
    }

    d = dkn_policy_eval(&app->policy, &app->settings, &app->battery, &pred);

    /* A real backend only writes firmware when the computed target is worth it. */
    if (dkn_controller_supported(app->controller)) {
        long long day = dkn_time_epoch(&app->now) / 86400LL;
        int attempted_start = app->settings.start_pct;
        int target = app->settings.autostop_on ? d.cap_pct : app->settings.stop_pct;
        DknChargeState current;
        char codes[256] = "none";
        wchar_t message[384];

        memset(&current, 0, sizeof(current));
        (void)dkn_controller_read_state(app->controller, &current);

        if (dkn_stop_write_should(&app->stop_write, target, day)) {
            bool ok = dkn_controller_set_thresholds(app->controller, target,
                                                     attempted_start) &&
                      dkn_controller_set_charge_enabled(app->controller, false);
            int applied_start = dkn_controller_last_start(app->controller);
            int applied_stop = dkn_controller_last_stop(app->controller);
            bool adjusted = dkn_controller_last_adjusted(app->controller);

            (void)dkn_controller_last_codes(app->controller, codes, sizeof(codes));
            if (ok) {
                dkn_stop_write_mark(&app->stop_write, target, day);
            } else {
                /* Fail closed: never retry a denied write with elevated privileges. */
                dkn_controller_fallback_to_notify(app->controller);
                app->hardware_failed = true;
            }
            if (app->log_path[0] != L'\0') {
                (void)dkn_autostop_log_write(app->log_path, &app->now, attempted_start, target,
                                             current.start_pct, current.stop_pct, codes, ok);
            }
            if (adjusted) {
                (void)_snwprintf(message, 384,
                                 L"Requested start=%d stop=%d; adjusted to start=%d stop=%d "
                                 L"for this laptop.", attempted_start, target, applied_start,
                                 applied_stop);
                dkn_tray_balloon(app, L"Charge limits adjusted", message);
            }
            if (!ok) {
                (void)_snwprintf(message, 384,
                                 L"Write failed: attempted start=%d stop=%d, current "
                                 L"start=%d stop=%d. %S", attempted_start, target,
                                 current.start_pct, current.stop_pct, codes);
                dkn_tray_balloon(app, L"BIOS write rejected", message);
            }
        }
    }

    apply_decision(app, d);
    if (app->hardware_failed) {
        app->hardware_failed = false;
        dkn_tray_balloon(app, L"Hardware control unavailable",
                         L"The BIOS rejected a write (password or policy). "
                         L"Using notify-only mode.");
    }
    dkn_tray_update_tip(app);
}
