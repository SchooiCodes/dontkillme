# Manual test checklist (real Dell hardware)

**Do not run the write tests unless you are comfortable changing a BIOS battery
setting.** Run these on the target Dell Inspiron 15 3520, logged in as a user
with administrator rights. Every step has a read-only check first. If any
read-only check fails, stop: the app will use the notify-only backend instead.

## 0. Before you start

- Plug in AC power. Let the battery settle somewhere between 30% and 70%.
- Install Dell Command | Monitor or Dell Power Manager so the BIOS WMI provider
  is present. The provider lives in `root\dcim\sysman\biosattributes`.
- If a BIOS administrator password is set, note it: this build does **not**
  supply a password to `SetAttribute`, so writes will fail closed.
- Note the current values (read-only), in an elevated PowerShell:

  ```powershell
  Get-CimInstance -Namespace root\dcim\sysman\biosattributes -ClassName IntegerAttribute |
    Where-Object AttributeName -in 'CustomChargeStart','CustomChargeStop' |
    Select-Object AttributeName,CurrentValue,LowerBound,UpperBound
  Get-CimInstance -Namespace root\dcim\sysman\biosattributes -ClassName EnumerationAttribute |
    Where-Object AttributeName -eq 'PrimaryBattChargeCfg' |
    Select-Object AttributeName,CurrentValue
  ```

## 1. Probe (changes nothing)

```
DontKillMe.exe --probe
```

Expected on this model:

```
Dell WMI (BIOS attributes)  detect=YES  mode=... start=... stop=...
Notify-only                 detect=YES  interface present
Selected backend: Dell WMI (BIOS attributes)
Current charge limit: mode=... start=... stop=...
```

If `detect=NO` for Dell, the interface is not exposed on this BIOS. Stop here:
hardware control is unavailable and the tray will show `Backend: Notify-only`.

## 2. First write and backup

1. Start the app and set **Level Stop** to 85% and **Level Start** to 50%.
   (Dell's documented minimum start is 50%; the app clamps lower values up.)
2. Check that `%APPDATA%\DontKillMe\config.ini` now contains:

   ```ini
   [DellBackup]
   Saved=1
   Mode=<the mode from step 0>
   Start=<the start from step 0>
   Stop=<the stop from step 0>
   ```

3. Re-run the read-only PowerShell commands from step 0. Expected: mode
   `Custom`, start 50, stop 85. A mismatch means the write failed; the app
   writes a diagnostic to DebugView and stderr and falls back to notify-only.

## 3. Charge behaviour (hours)

1. Leave AC plugged in. The battery should charge to about 85% and hold.
2. Let it discharge below 50%. Charging should resume automatically (the Dell
   BIOS enforces `CustomChargeStart`; the app does not toggle modes here).
3. If the battery sits at a value below the stop threshold and never charges,
   check the tooltip's backend name and re-run `--probe`.

## 4. Restore paths

For each of these, run the PowerShell read-only commands afterwards and confirm
the values match step 0:

- **Global Off:** right-click the tray icon, choose `Global On/Off`. The original
  mode and thresholds should be restored once. Turning it back on re-applies the
  limit on the next 60 s tick.
- **Exit (default):** choose `Exit` from the tray menu. The Custom mode and
  thresholds should remain in place — the BIOS keeps enforcing them. This is
  expected, not a failure.
- **Exit (opt-in):** tick `Restore BIOS limit on exit`, then exit. Original
  values should be restored. Untick it afterwards if you want normal behaviour.
- **Crash:** the unhandled-exception filter restores only when
  `Restore BIOS limit on exit` is ticked. Deliberately crashing an app is not
  recommended. A forced `Task Manager → End task` ( TerminateProcess )
  **cannot** be intercepted by any application; use `DontKillMe.exe --restore`
  to restore from the saved backup.
- **`--restore`:** run `DontKillMe.exe --restore` from an elevated shell; it
  prints the values before and after and returns the original limit.
- **Uninstall:** `DontKillMe.exe --uninstall` restores the saved values and then
  deletes `config.ini` and `activity.log`.

## 5. Safety checks

- In config, try a Level Stop below 20 or above 100 by editing `config.ini`.
  On restart the app normalizes/clamps; it never sends a value outside 20..100
  to the BIOS, and never sends a Dell threshold outside 50..95 (start) or
  55..100 (stop).
- If a write is rejected, the tray tooltip should show the notify-only backend.
  That is the designed fallback.
- If the battery is ever stuck at a limit: run `--uninstall`; if that fails,
  reset the battery mode to `Standard` in BIOS setup or Dell Power Manager.

## Reporting results

Record, for each step: the exact command, the WMI output, the tooltip backend
name, and whether the restore matched the baseline. Do not report hardware
control as verified until step 3 has been observed on the real machine.
