/* Snapshot + tooltip: policy reason, battery visibility, bounded truncation. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "../src/model.h"
#include "../src/policy.h"
#include "../src/snapshot.h"

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-52s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

static DknDecision eval(DknPolicy *p, const DknSettings *s, const DknBattery *b,
                        const DknPrediction *pred)
{
    return dkn_policy_eval(p, s, b, pred);
}

static DknSnapshot build(const DknBattery *b, const DknDecision *d)
{
    DknSnapshot snap;
    DknTime t;
    memset(&snap, 0, sizeof(snap));
    memset(&t, 0, sizeof(t));
    dkn_snapshot_build(&snap, b, b->valid, d, DKN_BACKEND_DELL, false, false, &t);
    return snap;
}

int main(void)
{
    DknSettings s;
    DknBattery b;
    DknPrediction pred;
    DknPolicy p;
    DknDecision d;
    DknSnapshot snap;

    printf("Don't Kill Me - snapshot/tooltip harness\n");

    memset(&s, 0, sizeof(s));
    memset(&b, 0, sizeof(b));
    memset(&pred, 0, sizeof(pred));
    b.valid = true;
    b.ac = true;
    b.percent = 82;

    /* 1. have_battery must reflect the real reading. */
    s.global_on = true;
    s.stop_enabled = true;
    s.stop_pct = 85;
    s.start_enabled = true;
    s.start_pct = 70;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(snap.have_battery == true, "have_battery true for a valid reading");
    check(dkn_snapshot_have_battery(&b) == true, "visibility rule accepts a valid reading");
    check(snap.battery.valid == true && snap.battery.percent == 82, "battery copied");
    check(snap.ac_state == true, "ac_state copied");

    b.valid = false;
    b.percent = 0;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(snap.have_battery == false, "have_battery false for an invalid reading");
    check(dkn_snapshot_have_battery(&b) == false, "visibility rule rejects an invalid reading");

    /* 2. decision_reason must match policy.c for every branch. */
    b.valid = true;
    b.ac = true;
    b.percent = 82;

    s.global_on = false;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(strcmp(snap.decision_reason, "global off") == 0, "reason: global off");

    s.global_on = true;
    s.stop_enabled = true;
    s.start_enabled = true;
    s.stop_pct = 85;
    s.start_pct = 70;
    s.autostop_on = false;
    pred.ready = false;
    pred.unplug_within_2h = false;
    b.ac = true;
    b.percent = 90;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(strcmp(snap.decision_reason, "level stop") == 0, "reason: level stop");
    check(snap.decision_action == DKN_ACT_INHIBIT, "level stop inhibits");

    b.ac = false;
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(strcmp(snap.decision_reason, "AC unplugged") == 0, "reason: AC unplugged");
    check(snap.decision_action == DKN_ACT_ALLOW, "unplug releases the hold");

    b.ac = true;
    s.autostop_on = true;
    pred.ready = true;
    pred.unplug_within_2h = true;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(strcmp(snap.decision_reason, "autostop: unplug soon") == 0,
          "reason: autostop unplug soon");

    pred.unplug_within_2h = false;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(strcmp(snap.decision_reason, "autostop: hold at stop") == 0,
          "reason: autostop hold at stop");

    s.stop_enabled = false;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(strcmp(snap.decision_reason, "autostop: default 80") == 0,
          "reason: autostop default 80");

    s.autostop_on = false;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    check(strcmp(snap.decision_reason, "no limit") == 0, "reason: no limit");

    /* 3. Tooltip must stay short and never overflow the 128-wchar buffer. */
    s.autostop_on = false;
    s.stop_enabled = true;
    s.stop_pct = 85;
    b.percent = 82;
    dkn_policy_init(&p);
    d = eval(&p, &s, &b, &pred);
    snap = build(&b, &d);
    {
        wchar_t buf[130];
        size_t i;
        for (i = 0u; i < 130u; ++i) {
            buf[i] = (wchar_t)0xAAAA;
        }
        dkn_tooltip_format(buf, 128u, &snap);
        check(buf[127] == L'\0', "tooltip NUL-terminated within 128");
        check(wcslen(buf) < 128u, "tooltip length below 128");
        check(buf[128] == (wchar_t)0xAAAA, "tooltip does not write past cap");
        check(wcsstr(buf, L"82%") != NULL, "tooltip shows real percentage");
        check(wcscmp(buf, L"82% not charging | limit 85%") == 0, "tooltip: held on AC");
        snap.battery.charging = true;
        dkn_tooltip_format(buf, 128u, &snap);
        check(wcscmp(buf, L"82% charging | limit 85%") == 0, "tooltip: charging");
        snap.battery.percent = 90;
        snap.backend_kind = DKN_BACKEND_NOTIFY;
        dkn_tooltip_format(buf, 128u, &snap);
        check(wcscmp(buf, L"90% unplug now | limit 85%") == 0, "tooltip: notify-only over limit");
        snap.ac_state = false;
        snap.cap_pct = 100;
        dkn_tooltip_format(buf, 128u, &snap);
        check(wcscmp(buf, L"90% on battery | no limit") == 0, "tooltip: on battery, no limit");
        snap.have_battery = false;
        snap.decision_action = DKN_ACT_RESTORE;
        dkn_tooltip_format(buf, 128u, &snap);
        check(wcscmp(buf, L"battery unknown | protection off") == 0, "tooltip: off, no battery");
    }
    {
        wchar_t buf[2];
        buf[0] = L'X';
        buf[1] = L'Y';
        dkn_tooltip_format(buf, 1u, &snap);
        check(buf[0] == L'\0', "tooltip cap=1 yields empty string");
    }
    {
        wchar_t buf[8];
        size_t i;
        for (i = 0u; i < 8u; ++i) {
            buf[i] = L'Z';
        }
        dkn_tooltip_format(buf, 8u, &snap);
        check(buf[7] == L'\0', "tooltip small cap NUL-terminated");
    }

    /* 4. Failed writes must be visible in the snapshot. */
    {
        DknTime t;
        memset(&t, 0, sizeof(t));
        t.year = 2026;
        t.mon = 12;
        t.day = 7;
        dkn_snapshot_build(&snap, &b, true, &d, DKN_BACKEND_DELL, true, false, &t);
        check(snap.have_last_write == true, "last write flag set");
        check(snap.last_write_result == false, "failed write visible");
        check(snap.last_write_time.year == 2026 && snap.last_write_time.mon == 12,
              "last write time copied");
        dkn_snapshot_build(&snap, &b, true, &d, DKN_BACKEND_NOTIFY, false, false, &t);
        check(snap.have_last_write == false, "no write yet is distinct");
        check(snap.backend_kind == DKN_BACKEND_NOTIFY, "notify backend reported");
    }

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
