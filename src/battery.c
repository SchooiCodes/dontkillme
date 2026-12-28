#include "battery.h"

#include <windows.h>

bool dkn_battery_read(DknBattery *b)
{
    SYSTEM_POWER_STATUS st;

    if (!GetSystemPowerStatus(&st)) {
        return false;
    }

    /* 255 means the OS could not determine the charge level. */
    b->valid = (st.BatteryLifePercent <= 100u);
    b->percent = b->valid ? (int)st.BatteryLifePercent : 0;
    /* Flag 8 = charging; 255 = unknown status. */
    b->charging = st.BatteryFlag != 255u && (st.BatteryFlag & 8u) != 0u;
    /* 0 = offline, 1 = online, 255 = unknown. Treat unknown as not charging. */
    b->ac = (st.ACLineStatus == 1u);
    return true;
}

void dkn_time_now(DknTime *t)
{
    SYSTEMTIME st;
    GetLocalTime(&st);

    t->year = (int)st.wYear;
    t->mon = (int)st.wMonth;
    t->day = (int)st.wDay;
    t->hour = (int)st.wHour;
    t->min = (int)st.wMinute;
    t->sec = (int)st.wSecond;
    t->wday = (int)st.wDayOfWeek; /* Windows: 0 = Sunday. */
}
