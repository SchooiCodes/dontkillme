/* Hardware-free snapshot of app state for the tray tooltip and future UI. */
#ifndef DKN_SNAPSHOT_H
#define DKN_SNAPSHOT_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

#include "model.h"
#include "policy.h"

typedef enum {
    DKN_BACKEND_NONE = 0,
    DKN_BACKEND_DELL,
    DKN_BACKEND_NOTIFY
} DknBackendKind;

typedef struct {
    DknBattery battery;        /* percent, ac, valid */
    bool have_battery;         /* true when the reading is usable */
    bool ac_state;             /* explicit copy of battery.ac */
    DknAction decision_action;
    const char *decision_reason; /* points at policy.c's static reason */
    int cap_pct;
    DknBackendKind backend_kind;
    bool have_last_write;      /* false until this run attempts a write */
    bool last_write_result;
    DknTime last_write_time;
} DknSnapshot;

/* Fill a snapshot from already-computed state. Pure: no Win32, no I/O. */
void dkn_snapshot_build(DknSnapshot *out, const DknBattery *battery, bool have_battery,
                        const DknDecision *decision, DknBackendKind backend_kind,
                        bool have_last_write, bool last_write_result,
                        const DknTime *last_write_time);

/* The tray's visibility rule: a present, valid battery reading. */
bool dkn_snapshot_have_battery(const DknBattery *battery);

/* One-line status ("85% not charging | limit 85%"). Always NUL-terminated. */
void dkn_tooltip_format(wchar_t *out, size_t cap, const DknSnapshot *snap);

#endif /* DKN_SNAPSHOT_H */
