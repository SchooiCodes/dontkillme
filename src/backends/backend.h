/* The only interface through which policy may touch charge hardware. */
#ifndef DKN_BACKEND_H
#define DKN_BACKEND_H

#include <stdbool.h>

typedef struct {
    int start_pct;
    int stop_pct;
    char mode[64];
} DknChargeState;

typedef struct DknBackend {
    const char *name;
    /* true only when the backend can actually inhibit charging in hardware. */
    bool real_control;
    /* Read-only: confirm the interface exists and responds. Never writes. */
    bool (*detect)(void);
    /* false = stop charging, true = resume normal charging. */
    bool (*set_charge_inhibit)(bool inhibit);
    /* Optional capabilities; NULL means unsupported. */
    bool (*set_thresholds)(int stop_pct, int start_pct);
    bool (*restore_original)(void);
    bool (*read_state)(DknChargeState *out);
    bool (*last_codes)(char *buf, unsigned cap);
} DknBackend;

extern const DknBackend dkn_dell_wmi_backend;
extern const DknBackend dkn_null_backend;

/* Read-only step-by-step diagnostic used by --probe. */
void dkn_dell_diagnose(char *out, unsigned cap);

#endif /* DKN_BACKEND_H */
