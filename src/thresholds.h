/* Pure threshold normalization shared by every backend write path. */
#ifndef DKN_THRESHOLDS_H
#define DKN_THRESHOLDS_H

#include <stdbool.h>

typedef struct {
    int start;
    int stop;
    bool adjusted;
} DknThresholdPair;

#define DELL_START_MIN 50
#define DELL_START_MAX 95
#define DELL_STOP_MIN 55
#define DELL_STOP_MAX 100
#define DELL_MIN_GAP 5

DknThresholdPair dkn_thresholds_for_backend(bool dell_backend, int start, int stop);

#endif /* DKN_THRESHOLDS_H */
