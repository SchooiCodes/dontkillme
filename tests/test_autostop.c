/* Auto Stop harness: simulated unplug sequences, histogram and log parsing. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "../src/autostop.h"
#include "../src/model.h"

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-46s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

static void add_event(DknHist *h, int year, int mon, int day, int hour, int wday)
{
    DknTime t;
    t.year = year;
    t.mon = mon;
    t.day = day;
    t.hour = hour;
    t.min = 0;
    t.sec = 0;
    t.wday = wday;
    dkn_hist_add_unplug(h, &t);
}

static DknTime make_time(int mon, int day, int hour, int wday)
{
    DknTime t;
    t.year = 2026;
    t.mon = mon;
    t.day = day;
    t.hour = hour;
    t.min = 0;
    t.sec = 0;
    t.wday = wday;
    return t;
}

static void test_prediction(void)
{
    DknHist h;
    DknPrediction pred;
    DknTime now;
    int i;

    printf("\n== Weekday/hour histogram prediction ==\n");
    dkn_hist_init(&h);

    /* Habitual Monday 08:00 unplug, plus one Tuesday 17:00 unplug. */
    for (i = 0; i < 6; ++i) {
        add_event(&h, 2026, 11, 16, 8, 1);
    }
    add_event(&h, 2026, 11, 23, 8, 1);
    add_event(&h, 2026, 11, 17, 17, 2);

    check(h.total == 8u && h.counts[1][8] == 7u && h.counts[2][17] == 1u,
          "histogram bins match simulated events");

    now = make_time(11, 30, 6, 1);
    (void)dkn_autostop_predict(&h, &now, &pred);
    check(pred.ready && pred.unplug_within_2h, "Monday 06:00 -> unplug within 2h");

    now = make_time(11, 30, 9, 1);
    (void)dkn_autostop_predict(&h, &now, &pred);
    check(pred.ready && !pred.unplug_within_2h, "Monday 09:00 -> unplug far off");

    now = make_time(12, 1, 15, 2);
    (void)dkn_autostop_predict(&h, &now, &pred);
    check(pred.ready && pred.unplug_within_2h, "Tuesday 15:00 -> Tuesday mode applies");

    now = make_time(12, 3, 6, 4);
    (void)dkn_autostop_predict(&h, &now, &pred);
    check(pred.ready && pred.unplug_within_2h, "empty weekday falls back to global mode");
}

static void test_insufficient_data(void)
{
    DknHist h;
    DknPrediction pred;
    DknTime now = make_time(11, 30, 7, 1);

    printf("\n== Insufficient history ==\n");
    dkn_hist_init(&h);
    add_event(&h, 2026, 11, 16, 8, 1);
    add_event(&h, 2026, 11, 16, 8, 1);
    add_event(&h, 2026, 11, 16, 8, 1);

    (void)dkn_autostop_predict(&h, &now, &pred);
    check(!pred.ready && !pred.unplug_within_2h, "fewer than 7 unplugs -> not ready");
}

static void test_log_roundtrip(void)
{
    const wchar_t *path = L"test_autostop.log";
    DknHist h;
    DknPrediction pred;
    DknTime now = make_time(11, 30, 7, 1);
    DknTime sample = make_time(11, 16, 8, 1);
    DknTime later = make_time(11, 23, 8, 1);
    int i;
    FILE *existing = _wfopen(path, L"w");

    printf("\n== Log file round-trip ==\n");
    if (existing == NULL) {
        check(false, "open temp log for writing");
        return;
    }
    (void)fclose(existing);

    (void)dkn_autostop_log(path, &sample, 60, false, "SAMPLE");
    for (i = 0; i < 7; ++i) {
        (void)dkn_autostop_log(path, &sample, 85, false, "UNPLUG");
    }
    (void)dkn_autostop_log(path, &later, 85, false, "UNPLUG");

    check(dkn_hist_load(&h, path), "histogram loaded from log");
    check(h.total == 8u, "SAMPLE lines ignored, 8 UNPLUG lines counted");
    (void)dkn_autostop_predict(&h, &now, &pred);
    check(pred.ready && pred.unplug_within_2h, "logged history predicts Monday unplug");
    (void)_wremove(path);
}

int main(void)
{
    printf("Don't Kill Me - Auto Stop harness\n");
    test_prediction();
    test_insufficient_data();
    test_log_roundtrip();

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
