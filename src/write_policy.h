/* Pure policy for throttling firmware NVRAM writes. */
#ifndef DKN_WRITE_POLICY_H
#define DKN_WRITE_POLICY_H

#include <stdbool.h>

#define DKN_STOP_MIN_CHANGE 5
#define DKN_MAX_WRITES_PER_DAY 4

typedef struct {
    int last_stop;       /* 0 means no write has been made yet */
    int writes_today;
    long long day;       /* day index from epoch; 0 means unset */
} DknStopWritePolicy;

void dkn_stop_write_init(DknStopWritePolicy *p);

/* True only when a new stop threshold is worth a firmware write. */
bool dkn_stop_write_should(const DknStopWritePolicy *p, int target_stop, long long day);

void dkn_stop_write_mark(DknStopWritePolicy *p, int target_stop, long long day);
int dkn_stop_write_count(const DknStopWritePolicy *p);

#endif /* DKN_WRITE_POLICY_H */
