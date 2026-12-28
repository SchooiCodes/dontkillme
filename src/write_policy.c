#include "write_policy.h"

#include <stdlib.h>

void dkn_stop_write_init(DknStopWritePolicy *p)
{
    p->last_start = 0;
    p->last_stop = 0;
    p->writes_today = 0;
    p->day = 0;
}

void dkn_stop_write_forget(DknStopWritePolicy *p)
{
    p->last_start = 0;
    p->last_stop = 0;
}

bool dkn_stop_write_wanted(const DknStopWritePolicy *p, int start, int stop)
{
    return p->last_stop == 0 || abs(stop - p->last_stop) >= DKN_STOP_MIN_CHANGE ||
           abs(start - p->last_start) >= DKN_STOP_MIN_CHANGE;
}

bool dkn_stop_write_should(const DknStopWritePolicy *p, int start, int stop, long long day)
{
    return dkn_stop_write_wanted(p, start, stop) &&
           (p->day != day || p->writes_today < DKN_MAX_WRITES_PER_DAY);
}

void dkn_stop_write_mark(DknStopWritePolicy *p, int start, int stop, long long day)
{
    if (p->day != day) {
        p->day = day;
        p->writes_today = 0;
    }
    p->last_start = start;
    p->last_stop = stop;
    ++p->writes_today;
}

int dkn_stop_write_count(const DknStopWritePolicy *p)
{
    return p->writes_today;
}

bool dkn_stop_write_should_with_clock(const DknStopWritePolicy *p, int start, int stop,
                                      DknDayClock clock, void *ctx)
{
    if (clock == NULL) {
        return false;
    }
    return dkn_stop_write_should(p, start, stop, clock(ctx));
}

void dkn_stop_write_mark_with_clock(DknStopWritePolicy *p, int start, int stop,
                                    DknDayClock clock, void *ctx)
{
    if (clock != NULL) {
        dkn_stop_write_mark(p, start, stop, clock(ctx));
    }
}
