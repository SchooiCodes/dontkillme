#include "controller.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "backend.h"
#include "../thresholds.h"

/* Order matters: the first detecting backend wins. Notify-only is last. */
static const DknBackend *const k_backends[] = {
    &dkn_dell_wmi_backend,
    &dkn_null_backend
};

struct DknController {
    const DknBackend *backend;
    bool charge_enabled;
    int last_start;
    int last_stop;
    bool last_adjusted;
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

DknController *dkn_controller_create_with_backend(const DknBackend *backend)
{
    DknController *c = (DknController *)calloc(1u, sizeof(*c));

    if (c == NULL || backend == NULL) {
        free(c);
        return NULL;
    }
    c->backend = backend;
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

bool dkn_controller_set_thresholds(DknController *c, int stop_pct, int start_pct)
{
    DknThresholdPair pair;

    if (c == NULL || c->backend == NULL || c->backend->set_thresholds == NULL) {
        return false;
    }

    pair = dkn_thresholds_for_backend(dkn_controller_supported(c), start_pct, stop_pct);
    c->last_start = pair.start;
    c->last_stop = pair.stop;
    c->last_adjusted = pair.adjusted;
    /* Never send a value that was not normalized for the active backend. */
    return c->backend->set_thresholds(pair.stop, pair.start);
}

int dkn_controller_last_start(const DknController *c)
{
    return c != NULL ? c->last_start : 0;
}

int dkn_controller_last_stop(const DknController *c)
{
    return c != NULL ? c->last_stop : 0;
}

bool dkn_controller_last_adjusted(const DknController *c)
{
    return c != NULL && c->last_adjusted;
}

bool dkn_controller_last_codes(const DknController *c, char *buf, unsigned cap)
{
    if (c == NULL || c->backend == NULL || c->backend->last_codes == NULL) {
        if (buf != NULL && cap > 0u) {
            buf[0] = '\0';
        }
        return false;
    }
    return c->backend->last_codes(buf, cap);
}

bool dkn_controller_restore(DknController *c)
{
    bool ok;

    if (c == NULL || c->backend == NULL || c->backend->restore_original == NULL) {
        return true;
    }
    ok = c->backend->restore_original();
    if (ok) {
        c->charge_enabled = true;
    }
    return ok;
}

bool dkn_controller_read_state(DknController *c, DknChargeState *out)
{
    if (c == NULL || c->backend == NULL || c->backend->read_state == NULL || out == NULL) {
        return false;
    }
    return c->backend->read_state(out);
}

void dkn_controller_fallback_to_notify(DknController *c)
{
    if (c == NULL) {
        return;
    }
    c->backend = &dkn_null_backend;
    c->charge_enabled = true;
}

int dkn_controller_probe_all(DknBackendProbe *out, int cap)
{
    size_t i;
    int count = 0;

    if (out == NULL || cap <= 0) {
        return 0;
    }

    for (i = 0u; i < sizeof(k_backends) / sizeof(k_backends[0]) && count < cap; ++i) {
        const DknBackend *b = k_backends[i];
        DknChargeState state;

        memset(&out[count], 0, sizeof(out[count]));
        out[count].name = b->name;
        out[count].detected = b->detect();
        if (out[count].detected && b->read_state != NULL &&
            b->read_state(&state)) {
            (void)snprintf(out[count].detail, sizeof(out[count].detail),
                           "mode=%s start=%d%% stop=%d%%", state.mode, state.start_pct,
                           state.stop_pct);
        } else if (out[count].detected) {
            (void)snprintf(out[count].detail, sizeof(out[count].detail),
                           "interface present");
        } else {
            (void)snprintf(out[count].detail, sizeof(out[count].detail),
                           "not available on this machine");
        }
        ++count;
    }
    return count;
}
