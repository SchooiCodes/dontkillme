#include "controller.h"

#include <stdlib.h>

#include "backend.h"

/* Order matters: the first detecting backend wins. The stub never detects. */
static const DknBackend *const k_backends[] = {
    &dkn_vendor_stub_backend,
    &dkn_null_backend
};

struct DknController {
    const DknBackend *backend;
    bool charge_enabled;
};

DknController *dkn_controller_create(void)
{
    DknController *c = (DknController *)calloc(1u, sizeof(*c));
    size_t i;

    if (c == NULL) {
        return NULL;
    }

    for (i = 0u; i < sizeof(k_backends) / sizeof(k_backends[0]); ++i) {
        if (k_backends[i]->detect()) {
            c->backend = k_backends[i];
            break;
        }
    }
    if (c->backend == NULL) {
        c->backend = &dkn_null_backend;
    }
    c->charge_enabled = true;
    return c;
}

void dkn_controller_destroy(DknController *c)
{
    free(c);
}

bool dkn_controller_supported(const DknController *c)
{
    return c != NULL && c->backend != NULL && c->backend->real_control;
}

const char *dkn_controller_name(const DknController *c)
{
    if (c == NULL || c->backend == NULL) {
        return "unavailable";
    }
    return c->backend->name;
}

bool dkn_controller_charge_enabled(const DknController *c)
{
    return c != NULL && c->charge_enabled;
}

bool dkn_controller_set_charge_enabled(DknController *c, bool enabled)
{
    bool ok;

    if (c == NULL || c->backend == NULL) {
        return false;
    }
    ok = c->backend->set_charge_inhibit(!enabled);
    if (ok) {
        c->charge_enabled = enabled;
    }
    return ok;
}
