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

    if (b->percent >= cap) {
        if (!p->inhibited) {
            p->inhibited = true;
            d.action = DKN_ACT_INHIBIT;
            d.notify_unplug = true;
        }
    } else if (p->inhibited && s->start_enabled && b->percent <= s->start_pct) {
        p->inhibited = false;
        d.action = DKN_ACT_ALLOW;
        d.notify_plug = true;
    } else if (p->inhibited && !s->start_enabled) {
        /* Level Start off: resume as soon as charge drops below the cap. */
        p->inhibited = false;
        d.action = DKN_ACT_ALLOW;
        d.notify_plug = true;
    }

    return d;
}
