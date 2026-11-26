#include "thresholds.h"

static int clamp_i(int v, int lo, int hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

DknThresholdPair dkn_thresholds_for_backend(bool dell_backend, int start, int stop)
{
    DknThresholdPair out;

    out.start = start;
    out.stop = stop;
    out.adjusted = false;

    if (!dell_backend) {
        out.start = clamp_i(start, 0, 99);
        out.stop = clamp_i(stop, 1, 100);
        if (out.start >= out.stop) {
            out.start = out.stop - 1;
        }
    } else {
        out.start = clamp_i(start, DELL_START_MIN, DELL_START_MAX);
        out.stop = clamp_i(stop, DELL_STOP_MIN, DELL_STOP_MAX);
        if (out.stop - out.start < DELL_MIN_GAP) {
            if (out.start - DELL_MIN_GAP >= DELL_START_MIN) {
                out.start = out.stop - DELL_MIN_GAP;
            } else if (out.stop + DELL_MIN_GAP <= DELL_STOP_MAX) {
                out.stop = out.start + DELL_MIN_GAP;
            } else {
                out.start = out.stop - DELL_MIN_GAP;
            }
        }
    }

    out.adjusted = (out.start != start || out.stop != stop);
    return out;
}
