/* ChargeController facade: one interface for the rest of the app. */
#ifndef DKN_CONTROLLER_H
#define DKN_CONTROLLER_H

#include <stdbool.h>

typedef struct DknController DknController;

/* Select the first backend whose detect() succeeds; null backend is the fallback. */
DknController *dkn_controller_create(void);
void dkn_controller_destroy(DknController *c);

/* True when the selected backend can really inhibit charging in hardware. */
bool dkn_controller_supported(const DknController *c);
const char *dkn_controller_name(const DknController *c);
bool dkn_controller_charge_enabled(const DknController *c);

/* ChargeController API: enabled=false means "stop charging". */
bool dkn_controller_set_charge_enabled(DknController *c, bool enabled);

#endif /* DKN_CONTROLLER_H */
