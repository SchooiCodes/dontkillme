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
| Dell WMI | `src/backends/dell_wmi_backend.c` | read-only WMI probe | writes BIOS attributes, verifies by reading back | yes, when probe succeeds |
| Notify-only | `src/backends/null_backend.c` | always true | no-op, returns true | no |

## Dell Inspiron 15 3520 — researched interface

**Status: interface documented, model-specific support NOT verified on hardware.**
`detect()` fails closed unless this exact machine actually exposes and returns
the attributes below; otherwise the notify-only backend is selected.

### Evidence and source URLs

1. Dell WMI BIOS attribute management: namespace `root\dcim\sysman\biosattributes`,
   classes `EnumerationAttribute`, `IntegerAttribute` (properties `AttributeName`,
   `CurrentValue`, `PossibleValue`, `LowerBound`, `UpperBound`) and
   `BIOSAttributeInterface` with method `SetAttribute`, parameters
   `SecType`, `SecHndCount`, `SecHandle`, `AttributeName`, `AttributeValue`.
   Status codes: 0 success, 1 failed, 2 invalid parameter, 3 access denied,
   4 not supported, 5 memory error, 6 protocol error.
   - https://www.configjon.com/dell-bios-settings-management-wmi/
   - Dell's own guide referenced there:
     http://downloads.dell.com/manuals/common/dell-agentless-client-manageability.pdf
2. Dell documents the battery mode attribute as `PrimaryBattChargeCfg` with a
   `Custom` mode and the threshold attributes `CustomChargeStart` and
   `CustomChargeStop`:
   - https://dell.com/support/manuals/en-us/command-configure/dellcommandconfigure_ug_4.9/configuring-the-primarybatterycfg-option?guid=guid-01a582ab-d8a6-433b-b710-e62d5d27c24b&lang=en-us
   - https://dl.dell.com/topicspdf/command-configure_users-guide_en-us.pdf
   - https://dell.com/support/manuals/en-us/command-powershell-provider/dcpp_2_8_ug/using-the-primarybattchargecfg-feature?guid=guid-934fb5f8-9e50-4d17-9d11-578d5e43aa84&lang=en-us
3. Dell's documented ranges: `CustomChargeStart` 50–95, `CustomChargeStop`
   55–100, with at least a 5% gap. The Linux `dell-laptop` driver encodes the
   same rules (`CHARGE_START_MIN 50`, `CHARGE_END_MAX 100`, `CHARGE_MIN_DIFF 5`):
   - https://raw.githubusercontent.com/torvalds/linux/master/drivers/platform/x86/dell/dell-laptop.c
4. A working open-source Windows implementation reads those exact attributes
   from `root\dcim\sysman\biosattributes` and calls
   `BIOSAttributeInterface.SetAttribute`; it also writes stop before start when
   raising the start threshold, and start before stop when lowering it:
   - https://github.com/kavenr/dell-battery-manager
   - https://raw.githubusercontent.com/kavenr/dell-battery-manager/main/DellBatteryManager.ps1
5. Dell Power Manager is officially supported on Inspiron laptops, but support
   for an individual BIOS setting still depends on the installed BIOS:
   - https://www.dell.com/support/contents/en-us/article/product-support/self-support-knowledgebase/software-and-downloads/dell-power-manager

No source found confirms that the Inspiron 15 3520 BIOS exposes these
attributes. Therefore no value is assumed: the backend probes for
`PrimaryBattChargeCfg`, `CustomChargeStart` and `CustomChargeStop` on the real
machine and refuses to load if any is missing or unreadable. No IOCTL code,
ACPI method or registry key was invented.

### Safety contract

- `detect()` performs reads only (WMI queries and `GetObject`). It never calls
  `SetAttribute`.
- Before the first write, the current mode/start/stop are saved to
  `[DellBackup]` in `config.ini`. They are restored on exit, crash (unhandled
  exception filter), Global Off and `--uninstall`.
- Thresholds are clamped to the documented Dell ranges and additionally to the
  hard rule 20 ≤ value ≤ 100.
- Every write is followed by a read-back; a mismatch returns failure and the
  controller falls back to the notify-only backend.

## Adding another backend

1. Find primary documentation from the manufacturer. Record the exact WMI
   namespace/class/method or device interface and link it here.
2. Add `src/backends/<vendor>.c` implementing `detect()` and
   `set_charge_inhibit()`. `detect()` must fail closed when the interface is
   absent or the call is denied.
3. Set `real_control = true` only after hardware verification.
4. Register the backend in the `k_backends[]` array in
   `src/backends/controller.c`, ahead of the notify-only fallback.
5. Add a test that mocks the vendor call, and document the hardware used for
   verification. Do not claim support for models you did not test.
