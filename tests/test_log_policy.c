/* Log cadence (state change + slow heartbeat) and size-based rotation bounds. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "../src/autostop.h"
#include "../src/log_policy.h"
#include "../src/model.h"

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-52s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

static bool make_path(wchar_t *out, size_t cap, const wchar_t *dir, int suffix)
{
    int n = (suffix == 0) ? _snwprintf(out, cap, L"%s\\activity.log", dir)
                          : _snwprintf(out, cap, L"%s\\activity.log.%d", dir, suffix);
    return n >= 0 && (size_t)n < cap;
}

static bool write_bytes(const wchar_t *path, int count)
{
    FILE *f = _wfopen(path, L"wb");
    int i;

    if (f == NULL) {
        return false;
    }
    for (i = 0; i < count; ++i) {
        (void)fputc('x', f);
    }
    return fclose(f) == 0;
}

static bool file_exists(const wchar_t *path)
{
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

int main(void)
{
    DknLogState ls;
    DknBattery b;
    DknSettings s;
    DknDecision d;
    time_t t0 = 1000000;
    int heartbeats = 0;
    int i;
    wchar_t tmp[MAX_PATH];
    wchar_t dir[MAX_PATH];
    wchar_t path[MAX_PATH];
    wchar_t p1[MAX_PATH];
    wchar_t p2[MAX_PATH];
    wchar_t p3[MAX_PATH];
    wchar_t p4[MAX_PATH];

    printf("Don't Kill Me - log cadence/rotation harness\n");

    memset(&b, 0, sizeof(b));
    memset(&s, 0, sizeof(s));
    memset(&d, 0, sizeof(d));
    b.valid = true;
    b.ac = true;
    b.percent = 80;
    s.start_pct = 70;
    s.stop_pct = 85;
    d.action = DKN_ACT_NONE;

    /* Heartbeat is 12 minutes, not 1 minute. */
    dkn_log_state_init(&ls);
    check(dkn_log_next(&ls, &b, &d, &s, t0, DKN_HEARTBEAT_SECS) == DKN_LOG_NONE,
          "first observation primes without logging");
    check(dkn_log_next(&ls, &b, &d, &s, t0 + 60, DKN_HEARTBEAT_SECS) == DKN_LOG_NONE,
          "60 s: no log");
    check(dkn_log_next(&ls, &b, &d, &s, t0 + 719, DKN_HEARTBEAT_SECS) == DKN_LOG_NONE,
          "719 s: no log");
    check(dkn_log_next(&ls, &b, &d, &s, t0 + 720, DKN_HEARTBEAT_SECS) == DKN_LOG_HEARTBEAT,
          "720 s: heartbeat");

    /* State changes are logged promptly. */
    b.ac = false;
    check(dkn_log_next(&ls, &b, &d, &s, t0 + 721, DKN_HEARTBEAT_SECS) == DKN_LOG_UNPLUG,
          "AC lost: UNPLUG");
    b.ac = true;
    check(dkn_log_next(&ls, &b, &d, &s, t0 + 722, DKN_HEARTBEAT_SECS) == DKN_LOG_PLUG,
          "AC back: PLUG");
    d.action = DKN_ACT_INHIBIT;
    check(dkn_log_next(&ls, &b, &d, &s, t0 + 723, DKN_HEARTBEAT_SECS) == DKN_LOG_ACTION,
          "policy action change: ACTION");
    s.stop_pct = 90;
    check(dkn_log_next(&ls, &b, &d, &s, t0 + 724, DKN_HEARTBEAT_SECS) == DKN_LOG_LIMIT,
          "limit change: LIMIT");

    /* 60 s polling for one hour must not produce per-minute lines. */
    dkn_log_state_init(&ls);
    (void)dkn_log_next(&ls, &b, &d, &s, t0, DKN_HEARTBEAT_SECS);
    for (i = 1; i <= 60; ++i) {
        if (dkn_log_next(&ls, &b, &d, &s, t0 + (time_t)i * 60, DKN_HEARTBEAT_SECS) ==
            DKN_LOG_HEARTBEAT) {
            ++heartbeats;
        }
    }
    check(heartbeats == 5, "one hour at 60 s yields five heartbeats, not sixty");

    check(strcmp(dkn_log_event_name(DKN_LOG_HEARTBEAT), "SAMPLE") == 0, "heartbeat uses SAMPLE");

    /* Rotation bounds: keep exactly three old generations. */
    if (GetTempPathW(MAX_PATH, tmp) == 0u ||
        _snwprintf(dir, MAX_PATH, L"%sdkntest_%lu", tmp,
                   (unsigned long)GetCurrentProcessId()) < 0) {
        check(false, "temp path available");
    } else {
        (void)CreateDirectoryW(dir, NULL);
        check(make_path(path, MAX_PATH, dir, 0), "build log path");
        check(make_path(p1, MAX_PATH, dir, 1) && make_path(p2, MAX_PATH, dir, 2) &&
                  make_path(p3, MAX_PATH, dir, 3) && make_path(p4, MAX_PATH, dir, 4),
              "build rotated paths");

        DeleteFileW(path);
        DeleteFileW(p1);
        DeleteFileW(p2);
        DeleteFileW(p3);
        DeleteFileW(p4);

        check(dkn_log_rotate(path, 16u, 3), "missing file rotates as a no-op");

        check(write_bytes(path, 4), "write small log");
        check(dkn_log_rotate(path, 16u, 3), "small file not rotated");
        check(file_exists(path) && !file_exists(p1), "small file stays in place");

        check(write_bytes(path, 32), "write oversized log");
        check(dkn_log_rotate(path, 16u, 3), "rotate once");
        check(!file_exists(path) && file_exists(p1), "oversized file becomes .1");

        check(write_bytes(path, 32), "write oversized log 2");
        check(dkn_log_rotate(path, 16u, 3), "rotate twice");
        check(file_exists(p1) && file_exists(p2), "second rotation shifts to .2");

        check(write_bytes(path, 32), "write oversized log 3");
        check(dkn_log_rotate(path, 16u, 3), "rotate three times");
        check(file_exists(p1) && file_exists(p2) && file_exists(p3), "reaches .3");

        check(write_bytes(path, 32), "write oversized log 4");
        check(dkn_log_rotate(path, 16u, 3), "rotate four times");
        check(!file_exists(p4), "never creates .4");
        check(file_exists(p1) && file_exists(p2) && file_exists(p3), "keeps three generations");

        DeleteFileW(path);
        DeleteFileW(p1);
        DeleteFileW(p2);
        DeleteFileW(p3);
        DeleteFileW(p4);
        (void)RemoveDirectoryW(dir);
    }

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
