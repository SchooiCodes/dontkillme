# Don't Kill Me

A Windows 10/11 tray application that protects laptop battery health by holding
a charge limit. C11, Win32 API only, no C++, no frameworks, no external
libraries and no network access.

> **Status:** on the development machine (Dell Inspiron 15 3520) the Dell BIOS
> WMI backend is **verified working**. Independent PowerShell reads confirmed
> writes to `CustomChargeStart`/`CustomChargeStop` and restores to the original
> `Custom/75/100`. What remains human-only is visual tray/balloon inspection
> and physically observing that charging stops — see
> [docs/manual-test-checklist.md](docs/manual-test-checklist.md).

## Features

- Tray icon with right-click menu:
  - **Global On/Off** — when Off, restores the original BIOS limit and takes no action.
  - **Level Stop: On/Off** plus percent presets (default 85%).
  - **Level Start: On/Off** plus percent presets (default 70% on Dell).
  - **Auto Stop: On/Off**.
  - **Start with Windows** (off by default; highest-privilege logon task).
  - **Restore BIOS limit on exit** (off by default).
  - **Exit**.
- Level Stop stops charging at X%; Level Start resumes at or below Y%, with
  **Y < X** enforced.
- Auto Stop logs battery samples every 60 s, learns weekday/hour unplug habits,
  and throttles firmware writes: at least 5 stop-points of change and at most
  4 writes per day, each logged as `ev=BIOS_WRITE`.
- Settings persist in `%APPDATA%\DontKillMe\config.ini`; the activity log is
  `%APPDATA%\DontKillMe\activity.log`. Original BIOS values are saved to
  `%APPDATA%\DontKillMe\original-limits.json`.
- Unicode (wide) Win32 APIs are used throughout, so non-ASCII `%APPDATA%` paths
  work.
- The tray tooltip shows battery percentage, AC state, all toggles and the
  active backend.

## CLI

| Command | Effect |
| --- | --- |
| `--probe` | Read-only backend detection and current BIOS limit |
| `--apply <start> <stop>` | Validate, write and read back thresholds (start 50–95, stop 55–100, gap ≥ 5) |
| `--restore` | Restore the saved original limit (idempotent, no writes if already restored) |
| `--uninstall` | Restore, delete the logon task, remove `config.ini` and `activity.log` |
| `--selftest` | Headless tray-setting toggles plus one Level Stop 85 write, then restore |
| `--selftest keep` | Same, but leaves 70/85 for independent verification |
| `--selftest globaloff` | Same, but restores through the Global Off path |
| `--autostart on\|off\|query` | Create, delete or query the logon task |

All commands require elevation (the manifest requests `requireAdministrator`).
Emergency recovery is `tools/recover.ps1`.

## Build

```
build.bat
```

produces `DontKillMe.exe` with `-std=c11 -Wall -Wextra -Wpedantic` and zero
warnings. Alternatively:

```
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
ctest --test-dir build --output-on-failure
```

## Tests

```
tests\run_tests.bat
```

Runs seven hardware-free harnesses: `test_policy`, `test_autostop`,
`test_settings`, `test_restore`, `test_write_policy`, `test_wmi_result` and
`test_params`. The mock-clock tests prove the 5-point and
4-writes-per-day Auto Stop throttle. Hardware results are recorded with oracle
output in [docs/dev-log.md](docs/dev-log.md).

## Supported hardware

| Hardware | Charge control | Status |
| --- | --- | --- |
| Dell Inspiron 15 3520 | Dell BIOS WMI (`BIOSAttributeInterface.SetAttribute`) | Verified on this machine: writes and restores confirmed by independent PowerShell reads |
| Any Windows 10/11 laptop | none (notify-only fallback) | Fully working monitoring and tray balloons |

`detect()` fails closed unless the manufacturer, the three attributes and the
`SetAttribute` method are all present and readable. No IOCTL codes, ACPI methods
or registry charge keys were invented — see [docs/backends.md](docs/backends.md).

## Limitations

- Whether the laptop physically stops charging at the written limit is not
  machine-verifiable; that is a human check.
- A forced process kill (`TerminateProcess`) cannot be intercepted; use
  `--restore` or `tools/recover.ps1`.
- A BIOS administrator password is not supplied; writes fail closed and the
  app falls back to notify-only.
- Auto Stop needs 7 or more unplug events spanning at least 7 days before it
  predicts; until then it holds at Level Stop (or 80% if Level Stop is off).
- Percent selection uses fixed presets rather than free numeric entry.

## Decisions

1. Both `build.bat` and CMake are provided to satisfy both build requests.
2. Level Start off resumes as soon as the level falls below the active cap.
3. `cap == 100` means "no limit"; Auto Stop resumes a held charge when an
   unplug is predicted.
4. Auto Stop warms up over at least 7 unplug events and 7 days.
5. Every write path normalizes thresholds to 50–95 (start) and 55–100 (stop)
   with a gap of at least 5; older configs with `LevelStart=15` are migrated to
   70 on load. The tray menu only offers valid percentages for the active
   backend, and an adjusted write shows a balloon naming the values used.
6. With real hardware, the BIOS enforces start/stop hysteresis, so the app does
   not toggle modes on every sample.
7. Exit does not restore by default — the BIOS keeps enforcing the limit.
8. `Start with Windows` uses the built-in `schtasks.exe`, not a new service.

## Layout

```
src/              app, tray, settings, battery, policy, autostop, selftest
src/backends/     backend interface, controller, null/Dell backends, params, result
tests/            hardware-free logic tests
tools/            recover.ps1
docs/             auto-stop.md, backends.md, dev-log.md, manual-test-checklist.md
```

## License

MIT — see [LICENSE](LICENSE).
