#include <stddef.h>

#include "policy.h"

void dkn_policy_init(DknPolicy *p)
{
    p->inhibited = false;
}

DknDecision dkn_policy_eval(DknPolicy *p, const DknSettings *s, const DknBattery *b,
                            const DknPrediction *pred)
{
    DknDecision d;
    int cap;

    d.action = DKN_ACT_NONE;
    d.notify_unplug = false;
    d.notify_plug = false;
    d.cap_pct = 100;
    d.reason = "idle";

    /* Global Off overrides every other rule and must restore normal charging. */
    if (!s->global_on) {
        p->inhibited = false;
        d.action = DKN_ACT_RESTORE;
        d.reason = "global off";
        return d;
    }

    /* Without a valid reading, or when running on battery, do not interfere. */
    if (!b->valid || !b->ac) {
        if (p->inhibited) {
            p->inhibited = false;
            d.action = DKN_ACT_ALLOW;
            d.reason = "AC unplugged";
        }
        return d;
    }

    if (s->autostop_on && pred != NULL && pred->ready && pred->unplug_within_2h) {
        cap = 100;
        d.reason = "autostop: unplug soon";
    } else if (s->stop_enabled) {
        cap = s->stop_pct;
        d.reason = s->autostop_on ? "autostop: hold at stop" : "level stop";
    } else if (s->autostop_on) {
        cap = 80;
        d.reason = "autostop: default 80";
    } else {
        cap = 100;
        d.reason = "no limit";
    }
    d.cap_pct = cap;

    /* cap == 100 means "no limit": never inhibit, and resume a held charge. */
    if (cap < 100 && b->percent >= cap) {
        if (!p->inhibited) {
            p->inhibited = true;
            d.action = DKN_ACT_INHIBIT;
            d.notify_unplug = true;
        }
    } else if (p->inhibited && b->percent < cap) {
        bool resume = (s->start_enabled && b->percent <= s->start_pct) || !s->start_enabled ||
                      cap >= 100;
        if (resume) {
            p->inhibited = false;
            d.action = DKN_ACT_ALLOW;
            d.notify_plug = true;
        }
        /* Otherwise hold: hysteresis between Level Start and Level Stop. */
    }

    return d;
}
