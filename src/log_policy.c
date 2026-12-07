#include "log_policy.h"

#include <stddef.h>

void dkn_log_state_init(DknLogState *s)
{
    if (s == NULL) {
        return;
    }
    s->have_ac = false;
    s->last_ac = false;
    s->have_action = false;
    s->last_action = DKN_ACT_NONE;
    s->have_limits = false;
    s->last_start = 0;
    s->last_stop = 0;
    s->have_heartbeat = false;
    s->last_heartbeat = 0;
}

DknLogReason dkn_log_next(DknLogState *s, const DknBattery *b, const DknDecision *d,
                          const DknSettings *settings, time_t now, unsigned heartbeat_secs)
{
    if (s == NULL || b == NULL || settings == NULL) {
        return DKN_LOG_NONE;
    }

    /* Prime the AC state without emitting on the first observation. */
    if (b->valid && !s->have_ac) {
        s->have_ac = true;
        s->last_ac = b->ac;
    } else if (b->valid && b->ac != s->last_ac) {
        s->last_ac = b->ac;
        return b->ac ? DKN_LOG_PLUG : DKN_LOG_UNPLUG;
    }

    if (!s->have_limits) {
        s->have_limits = true;
        s->last_start = settings->start_pct;
        s->last_stop = settings->stop_pct;
    } else if (settings->start_pct != s->last_start || settings->stop_pct != s->last_stop) {
        s->last_start = settings->start_pct;
        s->last_stop = settings->stop_pct;
        return DKN_LOG_LIMIT;
    }

    if (d != NULL) {
        if (!s->have_action) {
            s->have_action = true;
            s->last_action = d->action;
        } else if (d->action != s->last_action) {
            s->last_action = d->action;
            return DKN_LOG_ACTION;
        }
    }

    if (!s->have_heartbeat) {
        s->have_heartbeat = true;
        s->last_heartbeat = now;
    } else if (heartbeat_secs > 0u && now - s->last_heartbeat >= (time_t)heartbeat_secs) {
        s->last_heartbeat = now;
        return DKN_LOG_HEARTBEAT;
    }

    return DKN_LOG_NONE;
}

const char *dkn_log_event_name(DknLogReason r)
{
    switch (r) {
    case DKN_LOG_UNPLUG: return "UNPLUG";
    case DKN_LOG_PLUG: return "PLUG";
    case DKN_LOG_ACTION: return "ACTION";
    case DKN_LOG_LIMIT: return "LIMIT";
    case DKN_LOG_HEARTBEAT: return "SAMPLE";
    case DKN_LOG_NONE:
    default: return NULL;
    }
}
