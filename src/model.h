/* Platform-neutral data types shared by policy, settings, logger and tests. */
#ifndef DKN_MODEL_H
#define DKN_MODEL_H

#include <stdbool.h>

typedef struct {
    bool global_on;
    bool stop_enabled;
    int stop_pct;   /* 1..100 */
    bool start_enabled;
    int start_pct;  /* 0..99, always < stop_pct */
    bool autostop_on;
    bool restore_on_exit; /* default off: the BIOS keeps enforcing the limit */
} DknSettings;

typedef struct {
    int percent; /* 0..100 */
    bool ac;     /* true when AC line is online */
    bool valid;  /* false when the OS could not read the battery */
    bool charging; /* Windows reports current flowing into the battery */
} DknBattery;

/* Mirror of SYSTEMTIME local time; 0=Sunday .. 6=Saturday. */
typedef struct {
    int year;
    int mon;
    int day;
    int hour;
    int min;
    int sec;
    int wday;
} DknTime;

typedef struct {
    bool ready;             /* enough history to make a prediction */
    bool unplug_within_2h;  /* a habitual unplug is close */
} DknPrediction;

/* Clamp percentages and enforce Level Start < Level Stop. */
void dkn_settings_normalize(DknSettings *s);

#endif /* DKN_MODEL_H */
