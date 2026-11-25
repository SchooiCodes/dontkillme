# Charge backends

Windows does not expose a universal "stop charging" API. All hardware access
therefore goes through one interface:

```c
typedef struct DknBackend {
    const char *name;
    bool real_control;
    bool (*detect)(void);
    bool (*set_charge_inhibit)(bool inhibit);
} DknBackend;
```

`ChargeController` (`src/backends/controller.c`) walks the backend list at
startup and selects the first backend whose `detect()` returns true. The
notify-only backend is last and always detects, so it is the fallback. The
tray tooltip shows the selected backend's `name`.

## Included backends

| Backend | File | `detect()` | `set_charge_inhibit()` | Real control |
| --- | --- | --- | --- | --- |
| Vendor stub | `src/backends/vendor_stub.c` | always false | returns false | no |
| Notify-only | `src/backends/null_backend.c` | always true | no-op, returns true | no |

### Notify-only (fallback)

This backend never touches hardware. When the policy crosses a threshold the
app shows a tray balloon: **"Unplug now"** at the stop limit and **"Plug back
in"** at the resume limit. It is fully functional and is what you get on this
build.

### Vendor stub

**Not implemented. Nothing about it is verified.** No laptop brand/model was
specified (the brief contains the literal placeholder `[BRAND/MODEL]`), and no
documented WMI class, ACPI method or IOCTL was supplied. Consequently this
stub deliberately fails `detect()` and can never be selected. No IOCTL codes,
ACPI method names or registry keys have been invented.

## Adding a real backend

Do this only with a *documented* interface for the exact hardware:

1. Find primary documentation from the manufacturer (or a reverse-engineered
   driver project with source and reproducible evidence). Record the exact
   WMI namespace/class/method or device interface and link it here.
2. Add `src/backends/<vendor>.c` implementing `detect()` and
   `set_charge_inhibit()`. `detect()` must fail closed when the interface is
   absent or the call is denied.
3. Set `real_control = true` only after hardware verification.
4. Register the backend in the `k_backends[]` array in
   `src/backends/controller.c`, ahead of the notify-only fallback.
5. Add a test that mocks the vendor call, and document the hardware used for
   verification. Do not claim support for models you did not test.

Until step 5 is genuinely completed on real hardware, keep `real_control`
false and describe the backend as unverified.
