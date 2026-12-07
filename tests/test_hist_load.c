/* AutoStop log sources: old per-minute logs, new event logs, and rotated files
 * must all produce the same UNPLUG histogram. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "../src/autostop.h"
#include "../src/model.h"

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-56s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

typedef struct {
    int mon;
    int day;
    int hour;
    unsigned wday;
} Ev;

static const Ev k_events[] = {
    {11, 16, 8, 1u},  {11, 16, 9, 1u},  {11, 17, 17, 2u}, {11, 18, 18, 3u},
    {11, 19, 19, 4u}, {11, 20, 20, 5u}, {11, 21, 21, 6u}, {11, 22, 22, 0u},
};
#define EVENT_COUNT (sizeof(k_events) / sizeof(k_events[0]))

static void expected_hist(DknHist *h)
{
    size_t i;

    dkn_hist_init(h);
    for (i = 0u; i < EVENT_COUNT; ++i) {
        DknTime t;
        memset(&t, 0, sizeof(t));
        t.year = 2026;
        t.mon = k_events[i].mon;
        t.day = k_events[i].day;
        t.hour = k_events[i].hour;
        t.wday = (int)k_events[i].wday;
        dkn_hist_add_unplug(h, &t);
    }
}

static bool hist_same(const DknHist *a, const DknHist *b)
{
    unsigned day;
    unsigned hour;

    if (a->total != b->total || a->earliest != b->earliest) {
        return false;
    }
    for (day = 0u; day < DKN_HIST_WDAYS; ++day) {
        for (hour = 0u; hour < DKN_HIST_HOURS; ++hour) {
            if (a->counts[day][hour] != b->counts[day][hour]) {
                return false;
            }
        }
    }
    return true;
}

static bool write_line(FILE *f, const char *text)
{
    return fputs(text, f) >= 0;
}

static bool write_file(const wchar_t *path, const char *const *lines, size_t count)
{
    FILE *f = _wfopen(path, L"w");
    size_t i;

    if (f == NULL) {
        return false;
    }
    for (i = 0u; i < count; ++i) {
        if (!write_line(f, lines[i])) {
            (void)fclose(f);
            return false;
        }
    }
    return fclose(f) == 0;
}

static void unplug_line(char *buf, size_t cap, const Ev *e)
{
    (void)snprintf(buf, cap, "2026-%02d-%02dT%02d:00:00 pct=85 ac=0 ev=UNPLUG\n", e->mon,
                   e->day, e->hour);
}

static void make_path(wchar_t *out, size_t cap, const wchar_t *dir, int suffix)
{
    if (suffix == 0) {
        (void)_snwprintf(out, cap, L"%s\\activity.log", dir);
    } else {
        (void)_snwprintf(out, cap, L"%s\\activity.log.%d", dir, suffix);
    }
}

int main(void)
{
    DknHist expected;
    DknHist loaded;
    char lines[64][160];
    const char *ptrs[64];
    size_t n;
    size_t i;
    wchar_t tmp[MAX_PATH];
    wchar_t dir[MAX_PATH];
    wchar_t current[MAX_PATH];
    wchar_t p1[MAX_PATH];
    wchar_t p2[MAX_PATH];
    wchar_t p3[MAX_PATH];

    printf("Don't Kill Me - AutoStop log source harness\n");

    expected_hist(&expected);

    if (GetTempPathW(MAX_PATH, tmp) == 0u) {
        check(false, "temp path available");
        return 1;
    }
    (void)_snwprintf(dir, MAX_PATH, L"%sdknauto_%lu", tmp,
                     (unsigned long)GetCurrentProcessId());
    (void)CreateDirectoryW(dir, NULL);
    make_path(current, MAX_PATH, dir, 0);
    make_path(p1, MAX_PATH, dir, 1);
    make_path(p2, MAX_PATH, dir, 2);
    make_path(p3, MAX_PATH, dir, 3);
    DeleteFileW(current);
    DeleteFileW(p1);
    DeleteFileW(p2);
    DeleteFileW(p3);

    /* 1. Old format: per-minute SAMPLE noise around the UNPLUG events. */
    n = 0u;
    for (i = 0u; i < EVENT_COUNT; ++i) {
        (void)snprintf(lines[n], sizeof(lines[n]),
                       "2026-%02d-%02dT%02d:00:00 pct=85 ac=1 ev=SAMPLE\n",
                       k_events[i].mon, k_events[i].day, k_events[i].hour);
        ptrs[n] = lines[n];
        ++n;
        unplug_line(lines[n], sizeof(lines[n]), &k_events[i]);
        ptrs[n] = lines[n];
        ++n;
    }
    check(write_file(current, ptrs, n), "write old-format log");
    memset(&loaded, 0, sizeof(loaded));
    check(dkn_hist_load(&loaded, current), "old-format log loads");
    check(hist_same(&expected, &loaded), "old format: same UNPLUG histogram");

    /* 2. New format: lifecycle/action/heartbeat events, still only UNPLUG counts. */
    n = 0u;
    (void)snprintf(lines[n], sizeof(lines[n]),
                   "2026-11-16T08:00:00 pct=85 ac=1 ev=STARTUP\n");
    ptrs[n] = lines[n];
    ++n;
    (void)snprintf(lines[n], sizeof(lines[n]),
                   "2026-11-16T08:00:00 pct=85 ac=1 ev=ACTION\n");
    ptrs[n] = lines[n];
    ++n;
    (void)snprintf(lines[n], sizeof(lines[n]),
                   "2026-11-16T08:00:00 pct=85 ac=1 ev=LIMIT\n");
    ptrs[n] = lines[n];
    ++n;
    for (i = 0u; i < EVENT_COUNT; ++i) {
        (void)snprintf(lines[n], sizeof(lines[n]),
                       "2026-%02d-%02dT%02d:00:00 pct=85 ac=1 ev=SAMPLE\n",
                       k_events[i].mon, k_events[i].day, k_events[i].hour);
        ptrs[n] = lines[n];
        ++n;
        unplug_line(lines[n], sizeof(lines[n]), &k_events[i]);
        ptrs[n] = lines[n];
        ++n;
    }
    (void)snprintf(lines[n], sizeof(lines[n]),
                   "2026-11-22T22:00:00 pct=85 ac=1 ev=SHUTDOWN\n");
    ptrs[n] = lines[n];
    ++n;
    check(write_file(current, ptrs, n), "write new-format log");
    memset(&loaded, 0, sizeof(loaded));
    check(dkn_hist_load(&loaded, current), "new-format log loads");
    check(hist_same(&expected, &loaded), "new format: same UNPLUG histogram");

    /* 3. Rotated: events split across .2, .1 and the current file. */
    DeleteFileW(current);
    DeleteFileW(p1);
    DeleteFileW(p2);
    {
        char e1[160];
        char e2[160];
        char e3[160];
        char e4[160];
        char e5[160];
        char e6[160];
        char e7[160];
        char e8[160];
        const char *a[4];
        const char *b[4];
        const char *c[4];

        unplug_line(e1, sizeof(e1), &k_events[0]);
        unplug_line(e2, sizeof(e2), &k_events[1]);
        unplug_line(e3, sizeof(e3), &k_events[2]);
        unplug_line(e4, sizeof(e4), &k_events[3]);
        unplug_line(e5, sizeof(e5), &k_events[4]);
        unplug_line(e6, sizeof(e6), &k_events[5]);
        unplug_line(e7, sizeof(e7), &k_events[6]);
        unplug_line(e8, sizeof(e8), &k_events[7]);

        a[0] = "2026-11-16T08:00:00 pct=85 ac=1 ev=SAMPLE\n";
        a[1] = e1;
        a[2] = e2;
        a[3] = "truncated corrupt line without a timestamp\n";
        check(write_file(p2, a, 4u), "write rotated .2");
        b[0] = e3;
        b[1] = "2026-11-18T18:00:00 pct=85 ac=1 ev=SAMPLE\n";
        b[2] = e4;
        b[3] = e5;
        check(write_file(p1, b, 4u), "write rotated .1");
        c[0] = e6;
        c[1] = e7;
        c[2] = "2026-11-22T22:00:00 pct=85 ac=1 ev=SHUTDOWN\n";
        c[3] = e8;
        check(write_file(current, c, 4u), "write current log");
    }
    memset(&loaded, 0, sizeof(loaded));
    check(dkn_hist_load(&loaded, current), "split log loads");
    check(hist_same(&expected, &loaded), "split across .2/.1/current: same histogram");

    /* 4. Only a rotated file exists: still load it. */
    DeleteFileW(current);
    DeleteFileW(p1);
    DeleteFileW(p2);
    {
        const char *one[8];
        char e[8][160];
        for (i = 0u; i < EVENT_COUNT; ++i) {
            unplug_line(e[i], sizeof(e[i]), &k_events[i]);
            one[i] = e[i];
        }
        check(write_file(p1, one, EVENT_COUNT), "write only .1");
    }
    memset(&loaded, 0, sizeof(loaded));
    check(dkn_hist_load(&loaded, current), "missing current file still loads .1");
    check(hist_same(&expected, &loaded), "rotated-only file: same histogram");

    /* 5. SAMPLE-only log contributes no unplugs and is not ready. */
    DeleteFileW(p1);
    {
        const char *samples[3];
        samples[0] = "2026-11-16T08:00:00 pct=85 ac=1 ev=SAMPLE\n";
        samples[1] = "2026-11-16T09:00:00 pct=85 ac=1 ev=SAMPLE\n";
        samples[2] = "2026-11-16T10:00:00 pct=85 ac=1 ev=SAMPLE\n";
        check(write_file(current, samples, 3u), "write SAMPLE-only log");
    }
    memset(&loaded, 0, sizeof(loaded));
    check(dkn_hist_load(&loaded, current), "SAMPLE-only log parses");
    check(loaded.total == 0u, "SAMPLE-only log has zero unplugs");
    {
        DknPrediction pred;
        DknTime now;
        memset(&now, 0, sizeof(now));
        now.year = 2026;
        now.mon = 11;
        now.day = 23;
        now.wday = 1;
        memset(&pred, 0, sizeof(pred));
        (void)dkn_autostop_predict(&loaded, &now, &pred);
        check(!pred.ready, "SAMPLE-only history is not ready");
    }

    DeleteFileW(current);
    DeleteFileW(p1);
    DeleteFileW(p2);
    DeleteFileW(p3);
    (void)RemoveDirectoryW(dir);

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
