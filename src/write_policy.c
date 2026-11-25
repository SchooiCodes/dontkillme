#include "write_policy.h"

#include <stdlib.h>

void dkn_stop_write_init(DknStopWritePolicy *p)
{
    p->last_stop = 0;
    p->writes_today = 0;
    p->day = 0;
}

bool dkn_stop_write_should(const DknStopWritePolicy *p, int target_stop, long long day)
{
    if (p->last_stop == target_stop) {
        return false;
    }
    if (p->last_stop != 0 && abs(target_stop - p->last_stop) < DKN_STOP_MIN_CHANGE) {
        return false;
    }
    if (p->day == day && p->writes_today >= DKN_MAX_WRITES_PER_DAY) {
        return false;
    }
    return true;
}

void dkn_stop_write_mark(DknStopWritePolicy *p, int target_stop, long long day)
{
    if (p->day != day) {
        p->day = day;
        p->writes_today = 0;
    }
    p->last_stop = target_stop;
    ++p->writes_today;
}

int dkn_stop_write_count(const DknStopWritePolicy *p)
{
    return p->writes_today;
}
