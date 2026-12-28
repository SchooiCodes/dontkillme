/* Drives the real dkn_app_refresh() with a fake battery, clock, tray and backend. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "../src/app.h"
#include "../src/tray.h"

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-60s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

/* ---- fakes ---- */
static DknBattery g_battery;
static DknTime g_now;
static int g_start, g_stop, g_writes, g_restores, g_reads, g_balloons;
static bool g_write_ok, g_restore_ok;
static wchar_t g_title[64];

bool dkn_battery_read(DknBattery *b)
{
    *b = g_battery;
    return true;
}

void dkn_time_now(DknTime *t)
{
    *t = g_now;
}

void dkn_tray_update_tip(struct App *app)
{
    (void)app;
}

void dkn_tray_balloon(struct App *app, const wchar_t *title, const wchar_t *text)
{
    (void)app;
    (void)text;
    ++g_balloons;
    (void)wcsncpy(g_title, title, 63);
}

static bool fake_detect(void)
{
    return true;
}

static bool fake_thresholds(int stop, int start)
{
    g_stop = stop;
    g_start = start;
    return true;
}

static bool fake_inhibit(bool inhibit)
{
    (void)inhibit;
    ++g_writes;
    return g_write_ok;
}

static bool fake_restore(void)
{
    ++g_restores;
    return g_restore_ok;
}

static bool fake_read(DknChargeState *out)
{
    ++g_reads;
    memset(out, 0, sizeof(*out));
    return true;
}

static const DknBackend fake_dell = {"Fake Dell", true, fake_detect, fake_inhibit,
                                     fake_thresholds, fake_restore, fake_read, NULL};

static void setup(App *app, const DknBackend *backend)
{
    memset(app, 0, sizeof(*app));
    app->settings.global_on = true;
    app->settings.stop_enabled = true;
    app->settings.stop_pct = 85;
    app->settings.start_enabled = true;
    app->settings.start_pct = 70;
    app->controller = dkn_controller_create_with_backend(backend);
    dkn_restore_policy_init(&app->restore_policy, true);
    dkn_policy_init(&app->policy);
    dkn_stop_write_init(&app->stop_write);
    dkn_log_state_init(&app->log_state);
    dkn_hist_init(&app->hist);

    memset(&g_battery, 0, sizeof(g_battery));
    g_battery.valid = true;
    g_battery.ac = true;
    g_battery.percent = 60;
    memset(&g_now, 0, sizeof(g_now));
    g_now.year = 2026;
    g_now.mon = 12;
    g_now.day = 7;
    g_now.hour = 12;
    g_now.wday = 1;
    g_start = g_stop = g_writes = g_restores = g_reads = g_balloons = 0;
    g_write_ok = g_restore_ok = true;
    g_title[0] = L'\0';
}

int main(void)
{
    static App app;
    int i;

    printf("Don't Kill Me - app refresh harness\n");

    setup(&app, &fake_dell);
    dkn_app_refresh(&app);
    check(g_writes == 1 && g_start == 70 && g_stop == 85, "startup writes 70/85");
    g_reads = 0;
    dkn_app_refresh(&app);
    check(g_writes == 1, "unchanged settings: no second write");
    check(g_reads == 0, "idle tick does not query the BIOS");

    app.settings.start_pct = 60;
    dkn_app_refresh(&app);
    check(g_writes == 2 && g_start == 60, "Level Start percent change reaches the BIOS");
    app.settings.start_enabled = false;
    dkn_app_refresh(&app);
    check(g_start == 80 && g_stop == 85, "Level Start off resumes right below the stop");
    app.settings.stop_enabled = false;
    dkn_app_refresh(&app);
    check(g_stop == 100 && g_start == 95, "Level Stop off removes the BIOS limit");
    dkn_controller_destroy(app.controller);

    setup(&app, &fake_dell);
    dkn_app_refresh(&app);
    app.settings.global_on = false;
    g_battery.percent = 55;
    dkn_app_refresh(&app);
    check(g_restores == 1, "Global Off restores once");
    check(app.have_battery && app.battery.percent == 55, "Global Off still reads the battery");
    app.settings.global_on = true;
    dkn_app_refresh(&app);
    check(g_writes == 2 && g_stop == 85, "Global On again rewrites the limit");
    app.settings.global_on = false;
    g_restore_ok = false;
    g_balloons = 0;
    dkn_app_refresh(&app);
    check(g_balloons == 1, "failed restore is reported");
    dkn_controller_destroy(app.controller);

    setup(&app, &fake_dell);
    app.settings.autostop_on = true;
    for (i = 0; i < 6; ++i) {
        g_battery.ac = (i % 2) == 0;
        dkn_app_refresh(&app);
    }
    check(g_writes == 1 && g_stop == 85, "Auto Stop: plug/unplug does not rewrite the BIOS");
    dkn_controller_destroy(app.controller);

    setup(&app, &fake_dell);
    app.settings.autostop_on = true;
    g_battery.percent = 84;
    app.hist.counts[1][13] = 7u;
    app.hist.total = 7u;
    app.hist.earliest = 1000000;
    dkn_app_refresh(&app);
    check(g_stop == 100 && g_start == 95, "Auto Stop: predicted unplug really tops up");
    dkn_controller_destroy(app.controller);

    setup(&app, &fake_dell);
    g_write_ok = false;
    dkn_app_refresh(&app);
    check(!dkn_controller_supported(app.controller), "failed write falls back to notify-only");
    check(g_balloons == 1, "failed write shows one balloon, not a stack");
    app.settings.global_on = false;
    dkn_app_refresh(&app);
    check(g_restores == 1, "Global Off after a failed write still restores the BIOS");
    dkn_controller_destroy(app.controller);

    setup(&app, &dkn_null_backend);
    g_battery.percent = 85;
    dkn_app_refresh(&app);
    check(wcscmp(g_title, L"Unplug now") == 0, "notify-only: unplug balloon at the stop level");
    g_battery.ac = false;
    dkn_app_refresh(&app);
    g_battery.percent = 70;
    g_balloons = 0;
    dkn_app_refresh(&app);
    dkn_app_refresh(&app);
    check(g_balloons == 1 && wcscmp(g_title, L"Plug back in") == 0,
          "notify-only: one plug-in balloon at the start level");
    dkn_controller_destroy(app.controller);

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
