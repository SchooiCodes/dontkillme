#include "model.h"

static int clamp_i(int v, int lo, int hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

void dkn_settings_normalize(DknSettings *s)
{
    s->stop_pct = clamp_i(s->stop_pct, 1, 100);
    s->start_pct = clamp_i(s->start_pct, 0, 99);

    /* Level Start must stay strictly below Level Stop (Y < X). */
    if (s->start_pct >= s->stop_pct) {
        s->start_pct = s->stop_pct - 1;
    }
}
