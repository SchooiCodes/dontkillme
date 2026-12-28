/* Reproduce bad log-line inputs and verify every write is normalized first. */
#include <stdio.h>

#include "../src/model.h"
#include "../src/policy.h"
#include "../src/thresholds.h"

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-56s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

int main(void)
{
    DknThresholdPair p;

    printf("Don't Kill Me - threshold normalization harness\n");

    /* Exact log-line case: start=15 stop=85, battery 85% on AC. */
    {
        DknSettings s;
        DknBattery b;
        DknPrediction pred = {false, false};
        DknPolicy policy;
        DknDecision d;

        s.global_on = true;
        s.stop_enabled = true;
        s.stop_pct = 85;
        s.start_enabled = true;
        s.start_pct = 15;
        s.autostop_on = false;
        s.restore_on_exit = false;
        b.percent = 85;
        b.ac = true;
        b.valid = true;
        dkn_policy_init(&policy);
        d = dkn_policy_eval(&policy, &s, &b, &pred);
        check(d.action == DKN_ACT_INHIBIT && d.cap_pct == 85,
              "85%% on AC with stop 85 reaches INHIBIT");

        p = dkn_thresholds_for_backend(true, s.start_pct, d.cap_pct);
        printf("  attempted start=%d stop=%d with pct=%d ac=1\n", s.start_pct, d.cap_pct,
               b.percent);
        check(p.start >= DELL_START_MIN && p.start <= DELL_START_MAX,
              "start normalized into Dell 50-95");
        check(p.stop >= DELL_STOP_MIN && p.stop <= DELL_STOP_MAX,
              "stop normalized into Dell 55-100");
        check(p.stop - p.start >= DELL_MIN_GAP, "gap >= 5 after normalization");
        check(p.start == 50 && p.stop == 85 && p.adjusted,
              "15/85 becomes nearest valid 50/85");
    }

    p = dkn_thresholds_for_backend(true, 85, 85);
    check(p.start == 80 && p.stop == 85 && p.adjusted,
          "gap violation 85/85 becomes 80/85");

    p = dkn_thresholds_for_backend(true, 70, 110);
    check(p.stop == 100 && p.adjusted && p.start == 70,
          "stop 110 clamped to 100");

    p = dkn_thresholds_for_backend(true, 70, 40);
    check(p.start == 50 && p.stop == 55 && p.adjusted,
          "stop 40 clamped to 55 and gap repaired");

    p = dkn_thresholds_for_backend(true, 54, 55);
    check(p.start == 50 && p.stop == 55, "gap repair never raises the chosen stop");

    p = dkn_thresholds_for_backend(true, 75, 100);
    check(p.start == 75 && p.stop == 100 && !p.adjusted,
          "already-valid 75/100 is untouched");

    p = dkn_thresholds_for_backend(false, 15, 85);
    check(p.start == 15 && p.stop == 85 && !p.adjusted,
          "notify-only keeps the full range");

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
