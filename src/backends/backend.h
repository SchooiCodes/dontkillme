/* The only interface through which policy may touch charge hardware. */
#ifndef DKN_BACKEND_H
#define DKN_BACKEND_H

#include <stdbool.h>

typedef struct DknBackend {
    const char *name;
    /* true only when the backend can actually inhibit charging in hardware. */
    bool real_control;
    bool (*detect)(void);
    bool (*set_charge_inhibit)(bool inhibit);
} DknBackend;

extern const DknBackend dkn_null_backend;
extern const DknBackend dkn_vendor_stub_backend;

#endif /* DKN_BACKEND_H */
