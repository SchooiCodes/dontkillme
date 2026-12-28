/* Pure policy for throttling firmware NVRAM writes. */
#ifndef DKN_WRITE_POLICY_H
#define DKN_WRITE_POLICY_H

#include <stdbool.h>

#define DKN_STOP_MIN_CHANGE 5
#define DKN_MAX_WRITES_PER_DAY 4

typedef struct {
    int last_start;
    int last_stop;       /* 0 means the BIOS does not hold our limit */
    int writes_today;
    long long day;       /* day index from epoch; 0 means unset */
} DknStopWritePolicy;

void dkn_stop_write_init(DknStopWritePolicy *p);

/* True when either threshold moved far enough to be worth a firmware write. */
bool dkn_stop_write_wanted(const DknStopWritePolicy *p, int start, int stop);
/* Wanted, and still inside the daily budget. */
bool dkn_stop_write_should(const DknStopWritePolicy *p, int start, int stop, long long day);
void dkn_stop_write_mark(DknStopWritePolicy *p, int start, int stop, long long day);
/* The BIOS no longer holds our limit (restored); keeps today's write count. */
void dkn_stop_write_forget(DknStopWritePolicy *p);

/* Mockable clock: returns a day index. Tests supply a deterministic clock. */
typedef long long (*DknDayClock)(void *ctx);
bool dkn_stop_write_should_with_clock(const DknStopWritePolicy *p, int start, int stop,
                                      DknDayClock clock, void *ctx);
void dkn_stop_write_mark_with_clock(DknStopWritePolicy *p, int start, int stop,
                                    DknDayClock clock, void *ctx);
int dkn_stop_write_count(const DknStopWritePolicy *p);

#endif /* DKN_WRITE_POLICY_H */
