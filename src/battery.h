#ifndef DKN_BATTERY_H
#define DKN_BATTERY_H

#include "model.h"

/* Read battery percentage and AC state via GetSystemPowerStatus. */
bool dkn_battery_read(DknBattery *b);

/* Snapshot local time into the platform-neutral DknTime struct. */
void dkn_time_now(DknTime *t);

#endif /* DKN_BATTERY_H */
