/* Pure log-cadence policy: state changes + a slow heartbeat, not every minute. */
#ifndef DKN_LOG_POLICY_H
#define DKN_LOG_POLICY_H

#include <stdbool.h>
#include <time.h>

#include "model.h"
#include "policy.h"

/* 12 minutes: about 120 lines/day instead of ~1440. */
#define DKN_HEARTBEAT_SECS 720u

typedef enum {
    DKN_LOG_NONE = 0,
    DKN_LOG_UNPLUG,
    DKN_LOG_PLUG,
    DKN_LOG_ACTION,
    DKN_LOG_LIMIT,
    DKN_LOG_HEARTBEAT
} DknLogReason;

typedef struct {
    bool have_ac;
    bool last_ac;
    bool have_action;
    DknAction last_action;
    bool have_limits;
    int last_start;
    int last_stop;
    bool have_heartbeat;
    time_t last_heartbeat;
} DknLogState;

void dkn_log_state_init(DknLogState *s);

/* Decide what (if anything) to append now. At most one event per call; the
 * state for that event is advanced so the next call can report other changes. */
DknLogReason dkn_log_next(DknLogState *s, const DknBattery *b, const DknDecision *d,
                          const DknSettings *settings, time_t now, unsigned heartbeat_secs);

/* Existing log event name for a reason (NULL for NONE). */
const char *dkn_log_event_name(DknLogReason r);

#endif /* DKN_LOG_POLICY_H */
