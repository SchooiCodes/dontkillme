/* Policy harness: feeds simulated (percent, AC, time) steps and prints decisions. */
#include <stdio.h>
#include <string.h>

#include "../src/model.h"
#include "../src/policy.h"

typedef struct {
    const char *label;
    int pct;
    bool ac;
    int wday;
    int hour;
    bool global_on;
    bool stop_on;
    int stop_pct;
    bool start_on;
    int start_pct;
    bool auto_on;
    bool pred_ready;
    bool pred_soon;
    DknAction expected;
    bool expect_unplug;
    bool expect_plug;
} Step;

static const char *action_name(DknAction a)
{
    switch (a) {
    case DKN_ACT_NONE: return "NONE";
    case DKN_ACT_INHIBIT: return "INHIBIT";
    case DKN_ACT_ALLOW: return "ALLOW";
    case DKN_ACT_RESTORE: return "RESTORE";
    default: return "?";
    }
}

static int run_sequence(const char *title, DknPolicy *p, const Step *steps, size_t count)
{
    size_t i;
    int failures = 0;

    dkn_policy_init(p);
    printf("\n== %s ==\n", title);
    printf("%-28s %5s %4s %7s %5s %-8s %s\n", "step", "pct", "AC", "time", "cap",
           "action", "reason");
    printf("%-28s %5s %4s %7s %5s %-8s %s\n", "----------------------------", "-----",
           "----", "-------", "-----", "--------", "------");

    for (i = 0u; i < count; ++i) {
        const Step *s = &steps[i];
        DknSettings cfg;
        DknBattery bat;
        DknPrediction pred;
        DknDecision d;

        memset(&cfg, 0, sizeof(cfg));
        cfg.global_on = s->global_on;
        cfg.stop_enabled = s->stop_on;
        cfg.stop_pct = s->stop_pct;
        cfg.start_enabled = s->start_on;
        cfg.start_pct = s->start_pct;
        cfg.autostop_on = s->auto_on;
        dkn_settings_normalize(&cfg);

        bat.percent = s->pct;
        bat.ac = s->ac;
        bat.valid = true;
        pred.ready = s->pred_ready;
        pred.unplug_within_2h = s->pred_soon;

        d = dkn_policy_eval(p, &cfg, &bat, &pred);

        printf("%-28s %5d %4s %2d:%02d %5d %-8s %s%s%s\n", s->label, s->pct,
               s->ac ? "AC" : "BAT", s->wday, s->hour, d.cap_pct, action_name(d.action),
               d.reason, d.notify_unplug ? " [notify:unplug]" : "",
               d.notify_plug ? " [notify:plug]" : "");

        if (d.action != s->expected || d.notify_unplug != s->expect_unplug ||
            d.notify_plug != s->expect_plug) {
            printf("  ^ FAIL: expected action=%s unplug=%d plug=%d\n",
                   action_name(s->expected), s->expect_unplug ? 1 : 0,
                   s->expect_plug ? 1 : 0);
            ++failures;
        }
    }
    return failures;
}

int main(void)
{
    DknPolicy p;
    int failures = 0;

    printf("Don't Kill Me - policy decision harness\n");

    {
        static const Step steps[] = {
            {"plug in at 80", 80, true, 1, 8, true, true, 85, true, 15, false, false, false,
             DKN_ACT_NONE, false, false},
            {"reach stop 85", 85, true, 1, 9, true, true, 85, true, 15, false, false, false,
             DKN_ACT_INHIBIT, true, false},
            {"still full at 86", 86, true, 1, 10, true, true, 85, true, 15, false, false, false,
             DKN_ACT_NONE, false, false},
            {"drain to 20", 20, true, 1, 11, true, true, 85, true, 15, false, false, false,
             DKN_ACT_NONE, false, false},
            {"reach start 15", 15, true, 1, 12, true, true, 85, true, 15, false, false, false,
             DKN_ACT_ALLOW, false, true},
            {"back to stop 85", 85, true, 1, 13, true, true, 85, true, 15, false, false, false,
             DKN_ACT_INHIBIT, true, false}
        };
        failures += run_sequence("Level Stop + Level Start", &p, steps,
                                 sizeof(steps) / sizeof(steps[0]));
    }

    {
        static const Step steps[] = {
            {"global off at 95", 95, true, 2, 8, false, true, 85, true, 15, false, false, false,
             DKN_ACT_RESTORE, false, false},
            {"global off at 10", 10, true, 2, 9, false, true, 85, true, 15, false, false, false,
             DKN_ACT_RESTORE, false, false},
            {"global off on battery", 50, false, 2, 10, false, true, 85, true, 15, false, false,
             false, DKN_ACT_RESTORE, false, false}
        };
        failures += run_sequence("Global Off disables all actions", &p, steps,
                                 sizeof(steps) / sizeof(steps[0]));
    }

    {
        static const Step steps[] = {
            {"unplug soon at 90", 90, true, 1, 8, true, true, 85, true, 15, true, true, true,
             DKN_ACT_NONE, false, false},
            {"far off at 90", 90, true, 1, 12, true, true, 85, true, 15, true, true, false,
             DKN_ACT_INHIBIT, true, false},
            {"far off at 84", 84, true, 1, 13, true, true, 85, true, 15, true, true, false,
             DKN_ACT_NONE, false, false},
            {"unplug soon at 84", 84, true, 1, 14, true, true, 85, true, 15, true, true, true,
             DKN_ACT_ALLOW, false, true},
            {"unplug soon at 100", 100, true, 1, 15, true, true, 85, true, 15, true, true, true,
             DKN_ACT_NONE, false, false},
            {"far off at 100", 100, true, 1, 16, true, true, 85, true, 15, true, true, false,
             DKN_ACT_INHIBIT, true, false}
        };
        failures += run_sequence("Auto Stop prediction", &p, steps,
                                 sizeof(steps) / sizeof(steps[0]));
    }

    {
        static const Step steps[] = {
            {"<7 days, 80 pct", 80, true, 3, 8, true, false, 85, false, 15, true, false, false,
             DKN_ACT_INHIBIT, true, false},
            {"<7 days, 79 pct", 79, true, 3, 9, true, false, 85, false, 15, true, false, false,
             DKN_ACT_ALLOW, false, true},
            {"unplug soon, 90 pct", 90, true, 3, 10, true, false, 85, false, 15, true, true, true,
             DKN_ACT_NONE, false, false}
        };
        failures += run_sequence("Auto Stop with Level Stop off", &p, steps,
                                 sizeof(steps) / sizeof(steps[0]));
    }

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
