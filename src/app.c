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

static void log_event(App *app, const char *event)
{
    if (app->log_path[0] != L'\0') {
        (void)dkn_autostop_log(app->log_path, &app->now, app->battery.percent,
                               app->battery.ac, event);
    }
}

static void log_usage(App *app, const DknDecision *d)
{
    time_t now_epoch = dkn_time_epoch(&app->now);
    DknLogReason reason;

    if (!app->logged_startup) {
        app->logged_startup = true;
        log_event(app, "STARTUP");
    }

    reason = dkn_log_next(&app->log_state, &app->battery, d, &app->settings, now_epoch,
                          DKN_HEARTBEAT_SECS);
    if (reason == DKN_LOG_UNPLUG) {
        dkn_hist_add_unplug(&app->hist, &app->now);
    }
    if (reason != DKN_LOG_NONE) {
        log_event(app, dkn_log_event_name(reason));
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
        /* Mirror the policy's Global Off branch so the tooltip is honest. */
        app->last_decision.action = DKN_ACT_RESTORE;
        app->last_decision.reason = "global off";
        app->last_decision.cap_pct = 100;
        app->last_decision.notify_unplug = false;
        app->last_decision.notify_plug = false;
        dkn_tray_update_tip(app);
        return; /* Global Off: no writes, no notifications, no sampling actions. */
    }

    if (!dkn_battery_read(&app->battery)) {
        app->battery.valid = false;
        app->battery.ac = false;
        app->battery.percent = 0;
    }
    /* FIX: have_battery must follow the reading, otherwise the tip says "unknown". */
    app->have_battery = dkn_snapshot_have_battery(&app->battery);
    dkn_time_now(&app->now);

    pred.ready = false;
    pred.unplug_within_2h = false;
    if (app->settings.autostop_on) {
        (void)dkn_autostop_predict(&app->hist, &app->now, &pred);
    }

    d = dkn_policy_eval(&app->policy, &app->settings, &app->battery, &pred);
    app->last_decision = d;
    log_usage(app, &d);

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
            app->have_last_write = true;
            app->last_write_ok = ok;
            app->last_write_time = app->now;
            if (ok) {
                app->applied_change = true;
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

void dkn_app_snapshot(const struct App *app, DknSnapshot *out)
{
    DknBackendKind kind = DKN_BACKEND_NONE;

    if (out == NULL) {
        return;
    }
    if (app == NULL) {
        dkn_snapshot_build(out, NULL, false, NULL, DKN_BACKEND_NONE, false, false, NULL);
        return;
    }
    if (app->controller != NULL) {
        kind = dkn_controller_supported(app->controller) ? DKN_BACKEND_DELL
                                                          : DKN_BACKEND_NOTIFY;
    }
    dkn_snapshot_build(out, &app->battery, app->have_battery, &app->last_decision, kind,
                       app->have_last_write, app->last_write_ok, &app->last_write_time);
}

void dkn_app_log_marker(struct App *app, const char *event)
{
    if (app == NULL || event == NULL) {
        return;
    }
    dkn_time_now(&app->now);
    log_event(app, event);
}
