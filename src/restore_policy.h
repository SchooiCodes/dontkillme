/* Pure state machine deciding when the original charge limit must be restored. */
#ifndef DKN_RESTORE_POLICY_H
#define DKN_RESTORE_POLICY_H

#include <stdbool.h>

typedef struct {
    bool global_on;
    bool restored_while_off;
} DknRestorePolicy;

void dkn_restore_policy_init(DknRestorePolicy *p, bool global_on);

/* Returns true exactly once per Global Off transition. */
bool dkn_restore_policy_should_restore(DknRestorePolicy *p, bool global_on, bool exiting);

/* Exit restores only when the user opted in (default off). */
bool dkn_restore_policy_on_exit(bool restore_on_exit);

/* Exit safety: a run that wrote thresholds must put the originals back. */
bool dkn_restore_policy_on_exit_changed(bool applied_change);

#endif /* DKN_RESTORE_POLICY_H */
