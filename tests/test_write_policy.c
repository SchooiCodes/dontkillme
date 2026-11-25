/* Firmware write budget: >=5 point change and at most 4 writes per day. */
#include <stdio.h>

#include "../src/write_policy.h"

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

    check(dkn_stop_write_should(&p, 80, 100), "first target writes immediately");
    dkn_stop_write_mark(&p, 80, 100);
    check(!dkn_stop_write_should(&p, 80, 100), "same target: no write");
    check(!dkn_stop_write_should(&p, 82, 100), "2-point change: no write");
    check(!dkn_stop_write_should(&p, 84, 100), "4-point change: no write");
    check(dkn_stop_write_should(&p, 85, 100), "5-point change: write allowed");
    dkn_stop_write_mark(&p, 85, 100);
    check(!dkn_stop_write_should(&p, 82, 100), "back by 3: no write");
    check(dkn_stop_write_should(&p, 80, 100), "back by 5: write allowed");
    dkn_stop_write_mark(&p, 80, 100);

    check(dkn_stop_write_should(&p, 90, 100), "fourth write allowed");
    dkn_stop_write_mark(&p, 90, 100);
    check(dkn_stop_write_count(&p) == 4, "four writes recorded");
    check(!dkn_stop_write_should(&p, 100, 100), "fifth write same day: blocked");

    check(dkn_stop_write_should(&p, 80, 101), "next day: budget resets");
    dkn_stop_write_mark(&p, 80, 101);
    check(dkn_stop_write_count(&p) == 1, "new day count starts at 1");

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
