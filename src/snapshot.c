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

/* What is happening right now, from Windows' own charging flag. */
static const wchar_t *status_word(const DknSnapshot *snap)
{
    if (!snap->have_battery) {
        return L"battery unknown";
    }
    if (!snap->ac_state) {
        return L"on battery";
    }
    if (snap->battery.charging) {
        /* Only the user can stop the charge when there is no hardware control. */
        return snap->backend_kind == DKN_BACKEND_NOTIFY && snap->cap_pct < 100 &&
                       snap->battery.percent >= snap->cap_pct
                   ? L"unplug now"
                   : L"charging";
    }
    return snap->battery.percent >= 100 ? L"full" : L"not charging";
}

void dkn_tooltip_format(wchar_t *out, size_t cap, const DknSnapshot *snap)
{
    wchar_t level[16] = L"";
    wchar_t limit[32] = L"no limit";

    if (out == NULL || cap == 0u) {
        return;
    }
    out[0] = L'\0';
    if (snap == NULL) {
        return;
    }

    if (snap->have_battery) {
        (void)_snwprintf(level, 16, L"%d%% ", snap->battery.percent);
    }
    if (snap->decision_action == DKN_ACT_RESTORE) {
        (void)_snwprintf(limit, 32, L"protection off");
    } else if (snap->cap_pct < 100) {
        (void)_snwprintf(limit, 32, L"limit %d%%", snap->cap_pct);
    }
    (void)_snwprintf(out, cap, L"%s%s | %s", level, status_word(snap), limit);
    /* _snwprintf may not terminate on truncation; force it. */
    out[cap - 1u] = L'\0';
}
