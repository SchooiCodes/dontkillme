#include "autostop.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#define SECONDS_PER_DAY ((time_t)86400)
#define MIN_UNPLUGS 7u
#define MIN_DAYS 7

/* Days from 1970-01-01 to the given civil date (Howard Hinnant's algorithm). */
static long long days_from_civil(int y, unsigned m, unsigned d)
{
    long long era;
    unsigned yoe;
    unsigned mp;
    unsigned doy;
    unsigned doe;

    y -= (m <= 2u);
    era = (y >= 0 ? (long long)y : (long long)y - 399) / 400;
    yoe = (unsigned)((long long)y - era * 400);
    mp = (unsigned)((int)m + ((int)m > 2 ? -3 : 9));
    doy = (153u * mp + 2u) / 5u + d - 1u;
    doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097LL + (long long)doe - 719468LL;
}

/* 1970-01-01 was a Thursday; 0 = Sunday here. */
static int weekday_from_date(int y, unsigned m, unsigned d)
{
    long long days = days_from_civil(y, m, d);
    long long wd = (days + 4) % 7;
    if (wd < 0) {
        wd += 7;
    }
    return (int)wd;
}

time_t dkn_time_epoch(const DknTime *t)
{
    long long days = days_from_civil(t->year, (unsigned)t->mon, (unsigned)t->day);
    long long secs = days * 86400LL + (long long)t->hour * 3600LL +
                     (long long)t->min * 60LL + (long long)t->sec;
    return (time_t)secs;
}

static bool valid_time(const DknTime *t)
{
    return t->year >= 2000 && t->mon >= 1 && t->mon <= 12 && t->day >= 1 && t->day <= 31 &&
           t->hour >= 0 && t->hour < 24 && t->min >= 0 && t->min < 60 &&
           t->sec >= 0 && t->sec < 60 && t->wday >= 0 && t->wday < 7;
}

void dkn_hist_init(DknHist *h)
{
    memset(h, 0, sizeof(*h));
}

void dkn_hist_add_unplug(DknHist *h, const DknTime *t)
{
    time_t epoch;

    if (!valid_time(t)) {
        return;
    }
    h->counts[t->wday][t->hour]++;
    h->total++;

    epoch = dkn_time_epoch(t);
    if (h->earliest == 0 || epoch < h->earliest) {
        h->earliest = epoch;
    }
}

static bool suffix_path(const wchar_t *path, int index, wchar_t *out, size_t cap)
{
    int n;

    if (path == NULL || out == NULL || cap == 0u) {
        return false;
    }
    n = (index <= 0) ? _snwprintf(out, cap, L"%s", path)
                     : _snwprintf(out, cap, L"%s.%d", path, index);
    return n >= 0 && (size_t)n < cap;
}

bool dkn_log_rotate(const wchar_t *path, unsigned long long max_bytes, int keep)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    unsigned long long size;
    wchar_t from[MAX_PATH + 16];
    wchar_t to[MAX_PATH + 16];
    int i;

    if (path == NULL) {
        return false;
    }
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fad)) {
        DWORD err = GetLastError();
        return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND;
    }

    size = ((unsigned long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
    if (size <= max_bytes) {
        return true;
    }
    if (keep < 1) {
        keep = 1;
    }

    /* Drop the oldest, shift .(k-1) -> .k ... .1 -> .2, then current -> .1. */
    if (!suffix_path(path, keep, to, MAX_PATH + 16)) {
        return false;
    }
    (void)DeleteFileW(to);
    for (i = keep - 1; i >= 1; --i) {
        if (!suffix_path(path, i, from, MAX_PATH + 16) ||
            !suffix_path(path, i + 1, to, MAX_PATH + 16)) {
            return false;
        }
        (void)MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING);
    }
    if (!suffix_path(path, 1, to, MAX_PATH + 16)) {
        return false;
    }
    (void)MoveFileExW(path, to, MOVEFILE_REPLACE_EXISTING);
    return true;
}

bool dkn_autostop_log(const wchar_t *path, const DknTime *t, int pct, bool ac, const char *event)
{
    FILE *f;

    (void)dkn_log_rotate(path, DKN_LOG_ROTATE_BYTES, DKN_LOG_KEEP);
    f = _wfopen(path, L"a");
    if (f == NULL) {
        return false;
    }
    (void)fprintf(f, "%04d-%02d-%02dT%02d:%02d:%02d pct=%d ac=%d ev=%s\n", t->year, t->mon,
                  t->day, t->hour, t->min, t->sec, pct, ac ? 1 : 0, event);
    return fclose(f) == 0;
}

bool dkn_autostop_log_write(const wchar_t *path, const DknTime *t, const DknBattery *b,
                            int attempted_start, int attempted_stop, int current_start,
                            int current_stop, const char *codes, bool ok)
{
    FILE *f;

    (void)dkn_log_rotate(path, DKN_LOG_ROTATE_BYTES, DKN_LOG_KEEP);
    f = _wfopen(path, L"a");
    if (f == NULL) {
        return false;
    }
    (void)fprintf(f, "%04d-%02d-%02dT%02d:%02d:%02d pct=%d ac=%d ev=BIOS_WRITE "
                     "attempted_start=%d attempted_stop=%d current_start=%d current_stop=%d "
                     "codes=%s ok=%d\n",
                  t->year, t->mon, t->day, t->hour, t->min, t->sec, b->percent,
                  b->ac ? 1 : 0, attempted_start, attempted_stop, current_start, current_stop,
                  codes != NULL ? codes : "none", ok ? 1 : 0);
    return fclose(f) == 0;
}

static bool hist_load_file(DknHist *h, const wchar_t *path)
{
    FILE *f;
    char line[256];
    bool any = false;

    f = _wfopen(path, L"r");
    if (f == NULL) {
        return false;
    }

    while (fgets(line, sizeof(line), f) != NULL) {
        int y, mo, d, hh, mm, ss, pct, ac;
        char event[32];
        DknTime t;
        time_t epoch;

        if (sscanf(line, "%4d-%2d-%2dT%2d:%2d:%2d pct=%d ac=%d ev=%31s", &y, &mo, &d,
                   &hh, &mm, &ss, &pct, &ac, event) != 9) {
            continue;
        }

        t.year = y;
        t.mon = mo;
        t.day = d;
        t.hour = hh;
        t.min = mm;
        t.sec = ss;
        t.wday = weekday_from_date(y, (unsigned)mo, (unsigned)d);
        if (!valid_time(&t)) {
            continue;
        }

        epoch = dkn_time_epoch(&t);
        if (h->earliest == 0 || epoch < h->earliest) {
            h->earliest = epoch;
        }
        any = true;

        if (strcmp(event, "UNPLUG") == 0) {
            dkn_hist_add_unplug(h, &t);
        }
    }

    (void)fclose(f);
    return any;
}

bool dkn_hist_load(DknHist *h, const wchar_t *path)
{
    wchar_t rotated[MAX_PATH + 16];
    bool any = false;
    int i;

    if (h == NULL || path == NULL) {
        return false;
    }
    dkn_hist_init(h);

    /* Oldest generation first, then .1, then the current file. */
    for (i = DKN_LOG_KEEP; i >= 1; --i) {
        if (suffix_path(path, i, rotated, MAX_PATH + 16) && hist_load_file(h, rotated)) {
            any = true;
        }
    }
    if (hist_load_file(h, path)) {
        any = true;
    }
    return any;
}

static int mode_hour_for_day(const DknHist *h, int wday)
{
    int best_hour = 0;
    unsigned best_count = 0u;
    int hour;

    for (hour = 0; hour < (int)DKN_HIST_HOURS; ++hour) {
        if (h->counts[wday][hour] > best_count) {
            best_count = h->counts[wday][hour];
            best_hour = hour;
        }
    }
    return best_hour;
}

/* Fallback when the current weekday has no samples: busiest hour over all days. */
static int global_mode_hour(const DknHist *h)
{
    int best_hour = 0;
    unsigned best_count = 0u;
    int wday;
    int hour;

    for (hour = 0; hour < (int)DKN_HIST_HOURS; ++hour) {
        unsigned sum = 0u;
        for (wday = 0; wday < (int)DKN_HIST_WDAYS; ++wday) {
            sum += h->counts[wday][hour];
        }
        if (sum > best_count) {
            best_count = sum;
            best_hour = hour;
        }
    }
    return best_hour;
}

bool dkn_autostop_predict(const DknHist *h, const DknTime *now, DknPrediction *out)
{
    time_t span;
    int day_total = 0;
    int hour;
    int target_hour;
    int delta;

    out->ready = false;
    out->unplug_within_2h = false;
    if (h == NULL || now == NULL || h->total < MIN_UNPLUGS || h->earliest == 0) {
        return false;
    }

    span = dkn_time_epoch(now) - h->earliest;
    if (now->wday < 0 || now->wday >= (int)DKN_HIST_WDAYS || span < MIN_DAYS * SECONDS_PER_DAY) {
        return false;
    }

    for (hour = 0; hour < (int)DKN_HIST_HOURS; ++hour) {
        day_total += (int)h->counts[now->wday][hour];
    }

    target_hour = (day_total > 0) ? mode_hour_for_day(h, now->wday) : global_mode_hour(h);
    if (h->total == 0u) {
        return false;
    }

    out->ready = true;
    delta = (target_hour - now->hour + 24) % 24;
    out->unplug_within_2h = (delta <= 2);
    return true;
}
