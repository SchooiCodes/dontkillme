#include <stddef.h>

#include "backend.h"

/* Always available. Does not touch hardware; the app shows a tray balloon
   telling the user to unplug or replug when a threshold is crossed. */
static bool null_detect(void)
{
    return true;
}

static bool null_set_charge_inhibit(bool inhibit)
{
    (void)inhibit;
    return true;
}

const DknBackend dkn_null_backend = {
    "Notify-only",
    false,
    null_detect,
    null_set_charge_inhibit,
    NULL,
    NULL,
    NULL,
    NULL
};
