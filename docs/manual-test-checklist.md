# Manual test checklist (human-only items)

All automated checks have been run on the development Dell Inspiron 15 3520.
Every BIOS write/restore was confirmed with an independent PowerShell read;
the audit trail is in [docs/dev-log.md](docs/dev-log.md). Only the items below
require a person.

The BIOS is currently restored to `PrimaryBattChargeCfg=Custom`,
`CustomChargeStart=75`, `CustomChargeStop=100`.

## 1. Tray visuals

- Click the tray icon and confirm the menu shows the status line, `Protection on`,
  the `Level Stop` and `Level Start` submenus, `Auto Stop`, `Start with Windows`,
  `Restore BIOS limit on exit` and `Exit`.
- Restart Explorer and confirm the icon comes back.
- Switch `Start with Windows` on, sign in on battery power and confirm the app runs
  and survives plugging and unplugging.
- Confirm checked states match `%APPDATA%\DontKillMe\config.ini`.
- Hover the icon and confirm the tooltip shows the battery percentage, charging
  state and limit.
- Trigger a threshold balloon (e.g. leave the notify-only backend on a test
  machine) and confirm the "Unplug now" / "Plug back in" pop-ups appear.

## 2. Physical charging behaviour

- With AC connected and the BIOS set to a limit below 100 (for example via
  `DontKillMe.exe --apply 70 85`), leave the laptop plugged in long enough to
  reach 85% and confirm the battery actually stops charging there.
- Discharge below 70% and confirm charging resumes.
- Restore afterwards with `DontKillMe.exe --restore` (or `tools/recover.ps1`),
  and confirm with the PowerShell read below that values are back to 75/100.

## Independent read command

```powershell
Get-CimInstance -Namespace root\dcim\sysman\biosattributes -ClassName IntegerAttribute |
  Where-Object AttributeName -in 'CustomChargeStart','CustomChargeStop' |
  Select-Object AttributeName,CurrentValue
```

Anything not listed above was verified programmatically and does not need
manual repetition.
