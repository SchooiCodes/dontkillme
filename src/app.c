#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "app.h"
#include "policy.h"
#include "tray.h"

/* The notify-only backend cannot change hardware, so it instructs the user.
 * With real hardware the BIOS enforces the written thresholds itself. */
static void notify_user(App *app, const DknDecision *d)
{
    if (dkn_controller_supported(app->controller)) {
        return;
    }
    if (d->notify_unplug) {
        dkn_tray_balloon(app, L"Unplug now",
                         L"Charge reached the stop level. Unplug to protect the battery.");
    } else if (d->notify_plug && !app->battery.ac) {
        dkn_tray_balloon(app, L"Plug back in",
                         L"Charge dropped to the resume level. Reconnect AC power.");
    }
}

/* Write the wanted limit to the BIOS, if it changed and the daily budget allows. */
static void apply_limit(App *app, const DknDecision *d)
{
    long long day = dkn_time_epoch(&app->now) / 86400LL;
    DknChargeState current;
    char codes[256] = "none";
    bool ok;

    app->write_deferred = false;
    if (!dkn_controller_supported(app->controller) ||
        !dkn_stop_write_wanted(&app->stop_write, d->start_pct, d->cap_pct)) {
        return;
    }
    if (!dkn_stop_write_should(&app->stop_write, d->start_pct, d->cap_pct, day)) {
        app->write_deferred = true;
        return;
    }

    memset(&current, 0, sizeof(current));
    (void)dkn_controller_read_state(app->controller, &current);
    ok = dkn_controller_set_thresholds(app->controller, d->cap_pct, d->start_pct) &&
         dkn_controller_set_charge_enabled(app->controller, false);
    (void)dkn_controller_last_codes(app->controller, codes, sizeof(codes));

    app->have_last_write = true;
    app->last_write_ok = ok;
    app->last_write_time = app->now;
    if (app->log_path[0] != L'\0') {
        (void)dkn_autostop_log_write(app->log_path, &app->now, &app->battery, d->start_pct,
                                     d->cap_pct, current.start_pct, current.stop_pct, codes, ok);
    }
    if (ok) {
        dkn_stop_write_mark(&app->stop_write, d->start_pct, d->cap_pct, day);
    } else {
        wchar_t message[256];

        /* Fail closed: never retry a denied write with elevated privileges. */
        dkn_controller_fallback_to_notify(app->controller);
        (void)_snwprintf(message, 256,
                         L"Could not set the limit to %d%%. Using notifications only until "
                         L"restart. A BIOS password can cause this; details are in activity.log.",
                         d->cap_pct);
        message[255] = L'\0';
        dkn_tray_balloon(app, L"BIOS write failed", message);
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

    if (!dkn_battery_read(&app->battery)) {
        memset(&app->battery, 0, sizeof(app->battery));
    }
    app->have_battery = dkn_snapshot_have_battery(&app->battery);
    dkn_time_now(&app->now);

    pred.ready = false;
    pred.unplug_within_2h = false;
    if (app->settings.autostop_on) {
        (void)dkn_autostop_predict(&app->hist, &app->now, &pred);
    }
    d = dkn_policy_eval(&app->policy, &app->settings, &app->battery, &pred);
    app->last_decision = d;

    if (dkn_restore_policy_should_restore(&app->restore_policy, app->settings.global_on, false)) {
        /* Our limit is gone from the BIOS: Global On must write it again. */
        dkn_stop_write_forget(&app->stop_write);
        if (!dkn_controller_restore(app->controller)) {
            dkn_tray_balloon(app, L"Restore failed",
                             L"The original BIOS charge limit could not be restored. "
                             L"Run DontKillMe.exe --restore to try again.");
        }
    }
    if (app->settings.global_on) {
        log_usage(app, &d);
        apply_limit(app, &d);
        notify_user(app, &d);
    } else {
        /* Global Off: no writes, notifications or logging. Forget the AC state so an
         * unplug that happened meanwhile is not logged with the wrong time later. */
        app->log_state.have_ac = false;
        app->write_deferred = false;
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

void dkn_app_shutdown(struct App *app)
{
    if (app == NULL || app->shut_down) {
        return;
    }
    app->shut_down = true;
    dkn_app_log_marker(app, "SHUTDOWN");
    /* The BIOS keeps enforcing the limit unless the user opted in to a restore. */
    if (dkn_restore_policy_on_exit(app->settings.restore_on_exit)) {
        (void)dkn_controller_restore(app->controller);
    }
}
