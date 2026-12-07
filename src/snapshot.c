#include "snapshot.h"

#include <stdio.h>
#include <string.h>

void dkn_snapshot_build(DknSnapshot *out, const DknBattery *battery, bool have_battery,
                        const DknDecision *decision, DknBackendKind backend_kind,
                        bool have_last_write, bool last_write_result,
                        const DknTime *last_write_time)
{
    if (out == NULL) {
        return;
    }

    memset(out, 0, sizeof(*out));
    if (battery != NULL) {
        out->battery = *battery;
    }
    out->have_battery = have_battery;
    out->ac_state = out->battery.ac;
    out->cap_pct = 100;
    out->backend_kind = backend_kind;
    out->have_last_write = have_last_write;
    out->last_write_result = last_write_result;
    if (last_write_time != NULL) {
        out->last_write_time = *last_write_time;
    }

    if (decision != NULL) {
        out->decision_action = decision->action;
        out->decision_reason = decision->reason != NULL ? decision->reason : "idle";
        out->cap_pct = decision->cap_pct;
    } else {
        out->decision_action = DKN_ACT_NONE;
        out->decision_reason = "idle";
    }
}

bool dkn_snapshot_have_battery(const DknBattery *battery)
{
    return battery != NULL && battery->valid;
}

static const wchar_t *status_word(const DknSnapshot *snap){
    if (snap == NULL || !snap->have_battery || !snap->battery.valid) {
        return L"unknown";
    }
    switch (snap->decision_action) {
    case DKN_ACT_INHIBIT:
        return L"holding";
    case DKN_ACT_ALLOW:
        return L"resuming";
    case DKN_ACT_RESTORE:
        return L"off";
    case DKN_ACT_NONE:
    default:
        return L"monitoring";
    }
}

void dkn_tooltip_format(wchar_t *out, size_t cap, const DknSnapshot *snap)
{
    const wchar_t *status;

    if (out == NULL || cap == 0u) {
        return;
    }
    out[0] = L'\0';
    if (snap == NULL) {
        return;
    }

    status = status_word(snap);
    if (!snap->have_battery || !snap->battery.valid) {
        (void)_snwprintf(out, cap, L"Battery unknown | Stop %d | %s", snap->cap_pct, status);
    } else {
        (void)_snwprintf(out, cap, L"%d%% %s | Stop %d | %s", snap->battery.percent,
                         snap->ac_state ? L"AC" : L"Battery", snap->cap_pct, status);
    }
    /* _snwprintf may not terminate on truncation; force it. */
    out[cap - 1u] = L'\0';
}
