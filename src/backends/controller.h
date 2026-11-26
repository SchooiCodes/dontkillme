/* ChargeController facade: one interface for the rest of the app. */
#ifndef DKN_CONTROLLER_H
#define DKN_CONTROLLER_H

#include <stdbool.h>

#include "backend.h"

typedef struct DknController DknController;

typedef struct {
    const char *name;
    bool detected;
    char detail[192];
} DknBackendProbe;

/* Select the first backend whose detect() succeeds; null backend is the fallback. */
DknController *dkn_controller_create(void);
/* Inject a backend for hardware-free tests; production never uses this. */
DknController *dkn_controller_create_with_backend(const DknBackend *backend);
void dkn_controller_destroy(DknController *c);

/* True when the selected backend can really inhibit charging in hardware. */
bool dkn_controller_supported(const DknController *c);
const char *dkn_controller_name(const DknController *c);
bool dkn_controller_charge_enabled(const DknController *c);

/* ChargeController API: enabled=false means "stop charging". */
bool dkn_controller_set_charge_enabled(DknController *c, bool enabled);

/* Thresholds are normalized for the selected backend before every write. */
bool dkn_controller_set_thresholds(DknController *c, int stop_pct, int start_pct);
int dkn_controller_last_start(const DknController *c);
int dkn_controller_last_stop(const DknController *c);
bool dkn_controller_last_adjusted(const DknController *c);
bool dkn_controller_last_codes(const DknController *c, char *buf, unsigned cap);
bool dkn_controller_restore(DknController *c);
bool dkn_controller_read_state(DknController *c, DknChargeState *out);

/* Fail closed: stop touching hardware and use the notify-only backend. */
void dkn_controller_fallback_to_notify(DknController *c);

/* Read-only probe of every backend, for `--probe`. Changes nothing. */
int dkn_controller_probe_all(DknBackendProbe *out, int cap);

#endif /* DKN_CONTROLLER_H */
