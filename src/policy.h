/* Pure policy: no Win32, no file I/O, no hardware. Unit-testable. */
#ifndef DKN_POLICY_H
#define DKN_POLICY_H

#include "model.h"

typedef enum {
    DKN_ACT_NONE = 0, /* keep the current charge-enabled state */
    DKN_ACT_INHIBIT,  /* stop charging */
    DKN_ACT_ALLOW,    /* resume charging */
    DKN_ACT_RESTORE   /* global off: restore normal charging */
} DknAction;

typedef struct {
    DknAction action;
    bool notify_unplug;
    bool notify_plug;
    int cap_pct;
    int start_pct; /* resume level that goes with cap_pct */
    const char *reason;
} DknDecision;

typedef struct {
    bool inhibited;
    bool plug_notified; /* "plug back in" already shown for this discharge */
} DknPolicy;

void dkn_policy_init(DknPolicy *p);

DknDecision dkn_policy_eval(DknPolicy *p, const DknSettings *s, const DknBattery *b,
                            const DknPrediction *pred);

#endif /* DKN_POLICY_H */
