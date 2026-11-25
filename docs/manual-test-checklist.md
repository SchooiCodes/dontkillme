# Manual test checklist (real Dell hardware)

**Do not run the write steps unless you are comfortable changing a BIOS battery
setting.** The exe has a `requireAdministrator` manifest, so every launch shows
a UAC prompt. Run the four steps below **in this exact order** from an elevated
shell on the Inspiron 15 3520. Steps 1 and 4 write to firmware NVRAM.

Baseline confirmed on this model: `PrimaryBattChargeCfg = Custom`,
`CustomChargeStart = 75` (range 50–95), `CustomChargeStop = 100` (range 55–100).

## Read-only confirmation command (use throughout)

```powershell
Get-CimInstance -Namespace root\dcim\sysman\biosattributes -ClassName EnumerationAttribute |
  Where-Object AttributeName -eq 'PrimaryBattChargeCfg' |
  Select-Object AttributeName,CurrentValue

Get-CimInstance -Namespace root\dcim\sysman\biosattributes -ClassName IntegerAttribute |
  Where-Object AttributeName -in 'CustomChargeStart','CustomChargeStop' |
  Select-Object AttributeName,CurrentValue,LowerBound,UpperBound
```

## Step 1 — probe (read-only)

```
DontKillMe.exe --probe
```

Expected:

```
dell detail: manufacturer=[Dell Inc.] coinit=0x0 create=0x0 connect=0x0 blanket=0x0
             connected=1 set_method=1 mode=1[Custom] start=1[75] stop=1[100]
Dell WMI (BIOS attributes)  detect=YES  mode=Custom start=75% stop=100%
Notify-only                 detect=YES  interface present
Selected backend: Dell WMI (BIOS attributes)
Current charge limit: mode=Custom start=75% stop=100%
```

If `detect=NO`, stop: no write will be attempted. Run the read-only confirmation
command and compare with the baseline above.

## Step 2 — apply a test limit (writes firmware)

```
DontKillMe.exe --apply 70 80
```

Expected output: `Before:` shows 75/100, `After:` shows 70/80, and
`RESULT: OK (verified by read-back)`.

Before this write, the app saves the original values to
`%APPDATA%\DontKillMe\config.ini`:

```ini
[DellBackup]
Saved=1
Mode=Custom
Start=75
Stop=100
```

Invalid ranges are rejected before any write; try `--apply 10 90` first if you
want to confirm the validation path (nothing is written).

If a BIOS administrator password blocks the write, the tool prints a clear
"BIOS write denied (status 3)" message and exits without changing anything.

## Step 3 — confirm outside the app

Run the read-only confirmation command above. Expected: mode `Custom`,
`CustomChargeStart = 70`, `CustomChargeStop = 80`. Optionally confirm the same
values in BIOS Setup or Dell Power Manager. Then inspect the log:

```
Get-Content "$env:APPDATA\DontKillMe\activity.log" | Select-String BIOS_WRITE
```

It should contain one `ev=BIOS_WRITE start=70 stop=80 ok=1` line.

## Step 4 — restore (writes firmware)

```
DontKillMe.exe --restore
```

Expected: `Before:` 70/80, `Restore: OK`, `After:` 75/100. Confirm with the
read-only command that the baseline is back.

## Further checks (optional)

- **Auto Stop budget:** enable Auto Stop and leave the app running. Each
  `ev=BIOS_WRITE` line should be at least 5 stop-points from the previous one,
  and no more than four per day.
- **Start with Windows:** tick the tray item, then check
  `schtasks /Query /TN DontKillMe`. The task is `ONLOGON` with `/RL HIGHEST` and
  is deleted by `--uninstall`.
- **Global Off:** restores the saved values once; turning it back on re-applies
  the limit.
- **Exit:** does **not** restore by default (the BIOS keeps enforcing Custom).
  Tick `Restore BIOS limit on exit` if you want the old behaviour.
- **Uninstall:** `DontKillMe.exe --uninstall` restores, removes the logon task,
  and deletes `config.ini` and `activity.log`.
- A forced `Task Manager → End task` cannot be intercepted; use `--restore` in
  that case.
