# Charge backends

Windows does not expose a universal "stop charging" API. All hardware access
therefore goes through one interface:

```c
typedef struct DknBackend {
    const char *name;
    bool real_control;
    bool (*detect)(void);
    bool (*set_charge_inhibit)(bool inhibit);
    /* Optional; NULL means unsupported. */
    bool (*set_thresholds)(int stop_pct, int start_pct);
    bool (*restore_original)(void);
    bool (*read_state)(DknChargeState *out);
    bool (*last_codes)(char *buf, unsigned cap);
} DknBackend;
```

`ChargeController` (`src/backends/controller.c`) walks the backend list at
startup and selects the first backend whose `detect()` returns true. The
notify-only backend is last and always detects, so it is the fallback. The
tray menu shows which kind is active.

## Included backends

| Backend | File | `detect()` | `set_charge_inhibit()` | Real control |
| --- | --- | --- | --- | --- |
| Dell WMI | `src/backends/dell_wmi_backend.c` | read-only WMI probe | writes BIOS attributes, verifies by reading back | yes, when probe succeeds |
| Notify-only | `src/backends/null_backend.c` | always true | no-op, returns true | no |

## Dell Inspiron 15 3520 — researched interface

**Status: verified on the development machine (see the elevated verification below).**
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

### Read-only diagnosis on the actual Inspiron 15 3520 (2026-11-25)

All commands below were **read-only**: namespace/class enumeration and instance
queries. No `SetAttribute` call, no config change and no other write was made.

Machine identity (read-only): `Win32_ComputerSystem` and SMBIOS both report
`Manufacturer = Dell Inc.`, `Model = Inspiron 15 3520`. The session ran as a
medium-integrity, non-elevated user (`BUILTIN\Administrators` appears only as a
deny-only group).

**Namespaces.** 135 namespaces were found under `root`. The relevant ones are:

```
root\dcim
root\dcim\sysman
root\dcim\sysman\biosattributes
root\dcim\sysman\diagnostics
root\dcim\sysman\iq
root\dcim\sysman\wmisecurity
root\Dell                       (namespace exists; class queries access-denied)
```

**Classes.** `root\dcim` and `root\dcim\sysman` each expose only the 65 built-in
system/meta classes; no `DCIM_*` provider classes are visible. The
`biosattributes` namespace exposes 72 classes, including:

```
BIOSAttributeInterface
BootOrder
CollectionAttribute
EnumerationAttribute
IntegerAttribute
SetBootOrder
StringAttribute
```

There is **no class named `BIOSEnumeration`** in any `root\dcim` namespace. The
enumeration class is `EnumerationAttribute`.

**`BIOSAttributeInterface`** properties: `Active` (Boolean), `InstanceName`
(String). Methods:

```
SetDefaultValue(AttributeName:String, SecHandle:UInt8Array, SecHndCount:UInt32, SecType:UInt32, Status:SInt32)
SetDefaultValues(AttributeCount:UInt32, AttributeNames:StringArray, SecHandle:UInt8Array, SecHndCount:UInt32, SecType:UInt32, Status:SInt32)
SetBIOSDefaults(DefaultType:UInt8, SecHandle:UInt8Array, SecHndCount:UInt32, SecType:UInt32, Status:SInt32)
SetAttribute(AttributeName:String, AttributeValue:String, SecHandle:UInt8Array, SecHndCount:UInt32, SecType:UInt32, Status:SInt32)
SetAttributes(AttributeCount:UInt32, AttributeNames:StringArray, AttributeValueNames:StringArray, SecHandle:UInt8Array, SecHndCount:UInt32, SecType:UInt32, Status:SInt32)
GetHelpString(AttributeName:String, HelpStrCount:UInt32, HelpString:UInt8Array, LangCode:String, Status:SInt32)
```

The parameter names match what the backend supplies; WMI binds by name, so the
different declaration order is harmless.

**`EnumerationAttribute`** properties: `AttributeName` (String), `CurrentValue`
(String), `DefaultValue`, `DisplayName`, `DisplayNameLangCode`, `InstanceName`,
`Modifiers`, `PossibleValue` (StringArray), `PossibleValueCount` (UInt32),
`ReadOnly` (UInt32), `ValueModifierCount`, `ValueModifiers`.
**`IntegerAttribute`** properties: `AttributeName`, `CurrentValue` (UInt32),
`DefaultValue`, `LowerBound`, `UpperBound`, `ScalarIncrement`, `ReadOnly`, plus
display-name fields. This matches the backend's assumptions.

**Instance access is denied.** Every instance query in the `dcim` namespaces
failed with `Access denied`, including `EnumerationAttribute`,
`IntegerAttribute`, `StringAttribute`, `CollectionAttribute`, `BootOrder`,
`BIOSAttributeInterface`, `PasswordObject` (wmisecurity) and `LegacyDiags`
(diagnostics). Both `Get-CimInstance` and the legacy `System.Management`
searcher failed identically. `__Namespace` instances in `root\dcim\sysman` were
readable (4 children).

**Result for `PrimaryBattChargeCfg`: UNKNOWN, not absent.** Because the
attribute instances cannot be read without elevation, this diagnosis cannot
confirm whether `PrimaryBattChargeCfg`, `CustomChargeStart` or
`CustomChargeStop` exist on this BIOS. The `detect()` result of `NO` is caused
by the `Access denied` on instance queries, not by a missing namespace or class.

Supporting observation: no Dell Command | Monitor or Dell Power Manager
installation or service was found (only Dell SupportAssist OS Recovery Plugin
and Dell Connected Service Delivery SubAgent). The provider classes are
registered, but their instances are ACL-restricted.

**Conclusion at that point:** the interface was present but not readable from a
non-elevated process. No write was attempted.

### Elevated verification (2026-11-26)

After adding a `requireAdministrator` manifest, an elevated
`DontKillMe.exe --probe` reported:

```
dell detail: manufacturer=[Dell Inc.] coinit=0x0 create=0x0 connect=0x0 blanket=0x0
             connected=1 set_method=1 mode=1[Custom] start=1[75] stop=1[100]
Dell WMI (BIOS attributes)  detect=YES  mode=Custom start=75% stop=100%
Notify-only                 detect=YES  interface present
Selected backend: Dell WMI (BIOS attributes)
Current charge limit: mode=Custom start=75% stop=100%
```

This matches the values confirmed independently from an elevated PowerShell:
`PrimaryBattChargeCfg = Custom`, `CustomChargeStart = 75` (50–95),
`CustomChargeStop = 100` (55–100). The namespace/class names are exactly
`root\dcim\sysman\biosattributes`, `EnumerationAttribute`, `IntegerAttribute`
and `BIOSAttributeInterface.SetAttribute`.

The earlier `detect() == NO` had two causes, both fixed in code, not by changing
WMI permissions:

1. `CoCreateInstance` used `CLSCTX_LOCAL_SERVER`, but `CLSID_WbemLocator` is
   registered only as `InprocServer32` (`wbemprox.dll`). It now uses
   `CLSCTX_INPROC_SERVER`.
2. Non-elevated instance queries return `Access denied`; the manifest makes the
   process always elevated.

`--probe` still performs reads only.

### SetAttribute call shape and result parsing (2026-11-26)

A user-reported bug showed that `DontKillMe.exe --apply 70 80` failed with a
misleading "possible BIOS admin password" message even though the same call
from elevated PowerShell succeeded (`Status=0`, `ReturnValue=True`). Findings:

**1. ExecMethod must target the instance path, not the class.** The working
reference call is:

```powershell
$i = Get-CimInstance -Namespace root\dcim\sysman\biosattributes -ClassName BIOSAttributeInterface
Invoke-CimMethod -InputObject $i -MethodName SetAttribute -Arguments @{
  AttributeName='CustomChargeStop'; AttributeValue='100'
  SecType=[uint32]0; SecHandle=[byte[]]@(); SecHndCount=[uint32]0 }
```

`Invoke-CimMethod -InputObject` executes against the instance's `__PATH`. The
C backend previously called `IWbemServices::ExecMethod` with the class name
`BIOSAttributeInterface` as the object path. It now obtains the single instance
with `SELECT * FROM BIOSAttributeInterface`, reads `__PATH`, and executes on
that path. The method signature is still taken from the class object via
`GetMethod("SetAttribute")`.

**2. Input parameter shapes matter.** `AttributeName` and `AttributeValue` are
BSTR strings (`AttributeValue='70'`, not a number), `SecType` and `SecHndCount`
are integer zero, and `SecHandle` is an empty `VT_ARRAY|VT_UI1` SAFEARRAY —
not `VT_NULL` or `VT_EMPTY`.

A later hardware run failed at `FAILED_STEP=Put(SecType)` with
`HRESULT=0x80041005 (WBEM_E_TYPE_MISMATCH)` while the same PowerShell call
succeeded. The C code had used `VT_UI4` plus `CIM_UINT32` for the two numeric
parameters. WMI expects `VT_I4` for these method parameters, and passing CIM
type `0` to `IWbemClassObject::Put` lets WMI infer the declared type. The fix:

| Parameter | VARIANT type | Value | CIM type passed |
| --- | --- | --- | --- |
| `SecType` | `VT_I4` | 0 | 0 (inferred) |
| `SecHndCount` | `VT_I4` | 0 | 0 (inferred) |
| `SecHandle` | `VT_ARRAY\|VT_UI1` | empty SAFEARRAY | 0, then `CIM_UINT8\|CIM_FLAG_ARRAY` on a type mismatch |
| `AttributeName` | `VT_BSTR` | attribute name | 0 (inferred) |
| `AttributeValue` | `VT_BSTR` | value string | 0 (inferred) |

The `SecHandle` fallback is local parameter construction, not a firmware
write: if `Put` returns `0x80041005` for it, the HRESULT is logged and `Put` is
retried once with `CIM_UINT8|CIM_FLAG_ARRAY`. No `ExecMethod` write is retried.

`src/backends/params.c` builds this table and `tests/test_params.c` checks every
chosen VARIANT type through a mock sink, so the type bug cannot regress without
a test failure.

**3. Result semantics.** `Status` is the documented SInt32 out-parameter;
`Status == 0` means success. `ReturnValue` is a VT_BOOL (`True` in the working
call) and is informational — it is **not** an error code and must not be treated
as a failure. On any failure the backend now prints the `ExecMethod` HRESULT,
the method `ReturnValue`, and the `Status` out-parameter, each in hex and
decimal. Only the documented access-denied code `Status = 3` is described as a
"possible BIOS administrator password"; every other failure is labelled
`unknown failure` with the raw codes. No generic "denied" message remains.

**4. Write order.** For `--apply 70 80` from `start=75, stop=100`, start is
lowered first (`70/100`, gap 30) and stop second (`70/80`, gap 10). When the
start must be raised, stop is written first. Every individual write is followed
by a read-back, and a write that would leave `stop - start < 5` is refused
before it happens.

`tests/test_wmi_result.c` covers the parsing with a mock backend: Status 0 +
True succeeds, Status 0 + False still succeeds, nonzero Status fails with raw
codes, and only Status 3 mentions a password.

### Step diagnostics on failure (2026-11-26)

`Dell backend:` messages and the detailed step log are written to **stdout**
(not stderr), so `DontKillMe.exe --apply <start> <stop> 2>&1` and plain stdout
capture both show them. Stderr is no longer redirected by the CLI console
attachment. On any failure the backend prints:

```
ExecQuery(BIOSAttributeInterface): HRESULT=0x... (...)
Enum.Next(instance): HRESULT=0x... (...) returned=...
Get(__PATH): HRESULT=0x... (...)
GetObject(BIOSAttributeInterface class): HRESULT=0x... (...)
GetMethod(SetAttribute): HRESULT=0x... (...)
SpawnInstance(in params): HRESULT=0x... (...)
Put(SecType): HRESULT=0x... (...)
Put(SecHndCount): HRESULT=0x... (...)
Put(SecHandle empty UInt8 array): HRESULT=0x... (...)
Put(AttributeName): HRESULT=0x... (...)
Put(AttributeValue): HRESULT=0x... (...)
ExecMethod: HRESULT=0x... (...)
Get(Status): HRESULT=0x... (...)
Get(ReturnValue): HRESULT=0x... (...)
Target=CustomChargeStop Value=80
RESULT: SetAttribute(...): HRESULT=... ReturnValue=... Status=...
FAILED_STEP=<name of the step that failed>
```

Each HRESULT is shown in hex and decimal. If the failure happens early, only
the steps reached are printed. `FAILED_STEP` is the first failing step (for
example `instance __PATH query`, `Put(AttributeValue)`, `ExecMethod` or
`result parsing`), which identifies where the PowerShell-equivalent call
diverged. No write is retried after a failure.

Because these diagnostics are emitted only on failure, a successful `--apply`
prints just `Before:`, `After:` and `RESULT: OK (verified by read-back)`.

### Safety contract

- `detect()` performs reads only (WMI queries and `GetObject`). It never calls
  `SetAttribute`.
- Before the first write, the current mode/start/stop are saved to
  `[DellBackup]` in `config.ini`; if that fails, nothing is written. They are
  restored on Global Off, `--restore` and `--uninstall`, and on exit or crash only
  when `Restore BIOS limit on exit` is on.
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
