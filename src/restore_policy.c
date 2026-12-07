#include "restore_policy.h"

void dkn_restore_policy_init(DknRestorePolicy *p, bool global_on)
{
    p->global_on = global_on;
    p->restored_while_off = false;
}

bool dkn_restore_policy_on_exit(bool restore_on_exit)
{
    return restore_on_exit;
}

bool dkn_restore_policy_on_exit_changed(bool applied_change)
{
    return applied_change;
}

bool dkn_restore_policy_should_restore(DknRestorePolicy *p, bool global_on, bool exiting)
{
    bool should = false;

    if (exiting) {
        should = true;
    } else if (!global_on && !p->restored_while_off) {
        should = true;
        p->restored_while_off = true;
    }

    if (global_on) {
        p->restored_while_off = false;
    }
    p->global_on = global_on;
    return should;
}
