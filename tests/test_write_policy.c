/* Firmware write budget: >=5 point change and at most 4 writes per day. */
#include <stdio.h>

#include "../src/write_policy.h"

typedef struct {
    long long day;
} MockClock;

static long long mock_day(void *ctx)
{
    return ((MockClock *)ctx)->day;
}

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-48s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

int main(void)
{
    DknStopWritePolicy p;

    printf("Don't Kill Me - firmware write policy harness\n");
    dkn_stop_write_init(&p);

    check(dkn_stop_write_should(&p, 50, 80, 100), "first target writes immediately");
    dkn_stop_write_mark(&p, 50, 80, 100);
    check(!dkn_stop_write_should(&p, 50, 80, 100), "same target: no write");
    check(!dkn_stop_write_should(&p, 50, 82, 100), "2-point change: no write");
    check(!dkn_stop_write_should(&p, 50, 84, 100), "4-point change: no write");
    check(dkn_stop_write_should(&p, 50, 85, 100), "5-point change: write allowed");
    dkn_stop_write_mark(&p, 50, 85, 100);
    check(!dkn_stop_write_should(&p, 50, 82, 100), "back by 3: no write");
    check(dkn_stop_write_should(&p, 50, 80, 100), "back by 5: write allowed");
    dkn_stop_write_mark(&p, 50, 80, 100);

    check(dkn_stop_write_should(&p, 50, 90, 100), "fourth write allowed");
    dkn_stop_write_mark(&p, 50, 90, 100);
    check(dkn_stop_write_count(&p) == 4, "four writes recorded");
    check(!dkn_stop_write_should(&p, 50, 100, 100), "fifth write same day: blocked");

    check(dkn_stop_write_should(&p, 50, 80, 101), "next day: budget resets");
    dkn_stop_write_mark(&p, 50, 80, 101);
    check(dkn_stop_write_count(&p) == 1, "new day count starts at 1");

    check(!dkn_stop_write_should(&p, 53, 80, 101), "start moved by 3: no write");
    check(dkn_stop_write_should(&p, 55, 80, 101), "start moved by 5: write allowed");
    dkn_stop_write_forget(&p);
    check(dkn_stop_write_should(&p, 50, 80, 101), "after a restore the same limit is rewritten");
    check(dkn_stop_write_count(&p) == 1, "restore does not reset the daily budget");

    /* Deterministic Auto Stop sequence driven by a mock clock. */
    {
        static const int decisions[] = {80, 81, 82, 85, 90, 93, 95};
        size_t i;
        int writes = 0;
        MockClock clock;
        DknStopWritePolicy auto_policy;

        clock.day = 100;
        dkn_stop_write_init(&auto_policy);
        printf("\n== Auto Stop decisions with mock clock (day 100) ==\n");
        for (i = 0u; i < sizeof(decisions) / sizeof(decisions[0]); ++i) {
            bool write = dkn_stop_write_should_with_clock(&auto_policy, 50, decisions[i], mock_day,
                                                           &clock);
            printf("  target=%d write=%s\n", decisions[i], write ? "YES" : "no");
            if (write) {
                dkn_stop_write_mark_with_clock(&auto_policy, 50, decisions[i], mock_day, &clock);
                ++writes;
            }
        }
        check(writes == 4, "only four writes in the mocked day");
        check(auto_policy.last_stop == 95, "fourth accepted target was 95");

        clock.day = 101;
        check(dkn_stop_write_should_with_clock(&auto_policy, 50, 85, mock_day, &clock),
              "mock clock next day resets the budget");
        dkn_stop_write_mark_with_clock(&auto_policy, 50, 85, mock_day, &clock);
        check(dkn_stop_write_count(&auto_policy) == 1, "mock next-day count is 1");
    }

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
