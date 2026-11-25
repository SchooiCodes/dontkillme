#include "backend.h"

/*
 * TODO: implement a real vendor backend.
 *
 * This stub is intentionally inert. Windows has no universal API to stop
 * battery charging, and no laptop brand/model or documented WMI/ACPI/IOCTL
 * interface was supplied for this build. Nothing here is verified hardware
 * behaviour: detect() always fails so it is never selected at runtime.
 *
 * See docs/backends.md for the grounding required before implementing one.
 */
static bool stub_detect(void)
{
    return false;
}

static bool stub_set_charge_inhibit(bool inhibit)
{
    (void)inhibit;
    return false;
}

const DknBackend dkn_vendor_stub_backend = {
    "Vendor (unverified stub)",
    false,
    stub_detect,
    stub_set_charge_inhibit
};
