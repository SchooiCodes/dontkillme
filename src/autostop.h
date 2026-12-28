/* Usage logger and deterministic weekday/hour unplug predictor. */
#ifndef DKN_AUTOSTOP_H
#define DKN_AUTOSTOP_H

#include <stdbool.h>
#include <time.h>

#include "model.h"

/* Safety-net rotation: keep the log bounded without losing recent history. */
#define DKN_LOG_ROTATE_BYTES (512u * 1024u)
#define DKN_LOG_KEEP 3

#define DKN_HIST_WDAYS 7u
#define DKN_HIST_HOURS 24u
#define DKN_HIST_BINS (DKN_HIST_WDAYS * DKN_HIST_HOURS)

typedef struct {
    unsigned counts[DKN_HIST_WDAYS][DKN_HIST_HOURS];
    unsigned total;
    time_t earliest;
} DknHist;

void dkn_hist_init(DknHist *h);
void dkn_hist_add_unplug(DknHist *h, const DknTime *t);

/* Seconds since 1970-01-01 UTC, computed without relying on local timezone. */
time_t dkn_time_epoch(const DknTime *t);

/* Append one event line to the log. event is an internal constant. */
bool dkn_autostop_log(const wchar_t *path, const DknTime *t, int pct, bool ac,
                      const char *event);

/* Record one firmware threshold write (event BIOS_WRITE) with full context. */
bool dkn_autostop_log_write(const wchar_t *path, const DknTime *t, const DknBattery *b,
                            int attempted_start, int attempted_stop, int current_start,
                            int current_stop, const char *codes, bool ok);

/* Rotate path -> path.1 -> ... -> path.keep when the file exceeds max_bytes.
 * Missing files are treated as success; this must never block logging. */
bool dkn_log_rotate(const wchar_t *path, unsigned long long max_bytes, int keep);

/* Rebuild the histogram from the log; returns false when the file is absent. */
bool dkn_hist_load(DknHist *h, const wchar_t *path);

/* Ready requires >=7 logged unplugs spanning >=7 days. */
bool dkn_autostop_predict(const DknHist *h, const DknTime *now, DknPrediction *out);

#endif /* DKN_AUTOSTOP_H */
