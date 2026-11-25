# Don't Kill Me

A small Windows 10/11 tray application that protects laptop battery health by
holding a charge limit and telling you when to unplug. Written in C11 with the
Win32 API only — no C++, no frameworks, no external libraries, no network
access.

> **Important:** Windows has no standard API to stop battery charging. This
> build adds a **Dell WMI backend** for the Inspiron 15 3520 using Dell's
> documented BIOS attribute interface, but it has **not been verified on real
> hardware**. `detect()` fails closed when the attributes are absent, in which
> case the app falls back to the fully working **notify-only backend** (tray
> balloons asking you to unplug/replug). See [docs/backends.md](docs/backends.md)
> and the [manual test checklist](docs/manual-test-checklist.md).

## Features

- Tray icon with right-click menu:
  - **Global On/Off** — when Off, no action is taken and normal charging is restored.
  - **Level Stop: On/Off** and a percent preset menu (default 85%).
  - **Level Start: On/Off** and a percent preset menu (default 15%).
  - **Auto Stop: On/Off**.
  - **Exit**.
- Level Stop stops charging at X%; Level Start resumes at or below Y%. The app
  enforces **Y < X**.
- Auto Stop samples battery state every 60 s, logs plug/unplug events, builds a
  weekday/hour unplug histogram, and allows 100% only when a habitual unplug
  is within ~2 hours. Details: [docs/auto-stop.md](docs/auto-stop.md).
- Settings persist in `%APPDATA%\DontKillMe\config.ini`; the log is
  `%APPDATA%\DontKillMe\activity.log`.
- The tray tooltip shows battery percentage, AC state, all toggles, and the
  active backend.
- CLI: `--probe` prints backend detection and the current limit (read-only);
  `--apply <start> <stop>` validates, writes and verifies thresholds;
  `--restore` restores the saved original; `--uninstall` restores, removes the
  logon task and deletes local config/log files.
- Optional `Start with Windows` tray item creates an ONLOGON Task Scheduler
  task with highest privileges (off by default; removed by `--uninstall`).
- Auto Stop throttles firmware writes: at least 5 stop-points of change, at most
  4 writes per day, each logged as `ev=BIOS_WRITE`.
- The original BIOS limit is saved before the first write and restored on
  Global Off, `--restore` and `--uninstall`. **Exit does not restore** by
  default because the BIOS keeps enforcing the limit; the optional tray item
  `Restore BIOS limit on exit` (default off) re-enables restore on exit/crash.

## Build

### Option A — build.bat (MinGW-w64 gcc)

Install MinGW-w64 (for example `scoop install mingw`) and run:

```
build.bat
```

This produces `DontKillMe.exe` with `-std=c11 -Wall -Wextra -Wpedantic` and
**zero warnings**. If `gcc` is not on `PATH`, the script also checks
`%USERPROFILE%\scoop\apps\mingw\current\bin\gcc.exe`.

### Option B — CMake

```
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
ctest --test-dir build --output-on-failure
```

If `gcc` is not on `PATH`, pass `-DCMAKE_C_COMPILER=<path-to-gcc.exe>` and
`-DCMAKE_MAKE_PROGRAM=<path-to-mingw32-make.exe>`. With MSVC, use the default
generator; MSVC builds use `/W4`.

## Tests

```
tests\run_tests.bat
```

This builds and runs four harnesses:

- `test_policy` prints a decision table for simulated (percent, AC, time)
  sequences and asserts thresholds, hysteresis, Auto Stop decisions and
  Global Off behaviour.
- `test_autostop` builds weekday/hour histograms from simulated unplug events
  and from a real log file, then checks predictions and the warm-up fallback.
- `test_settings` verifies `config.ini` round-trip and Y &lt; X enforcement.
- `test_restore` simulates the restore-on-Global-Off and restore-on-exit paths
  with a mock backend (no hardware).

Example policy output:

```
== Level Stop + Level Start ==
step                           pct   AC    time   cap action   reason
reach stop 85                   85   AC  1:09    85 INHIBIT  level stop [notify:unplug]
reach start 15                  15   AC  1:12    85 ALLOW    level stop [notify:plug]

== Global Off disables all actions ==
global off at 95                95   AC  2:08   100 RESTORE  global off
```

## Supported hardware

| Hardware | Charge control | Behaviour |
| --- | --- | --- |
| Dell Inspiron 15 3520 | Dell BIOS WMI (documented, **unverified**) | Writes `CustomChargeStart`/`CustomChargeStop`, verifies by reading back, restores on exit |
| Any Windows 10/11 laptop | none (notify-only) | Fully working monitoring and tray balloons |

The Dell backend is grounded in Dell's documented BIOS WMI interface, but no
source confirms that this specific BIOS exposes the attributes and no real
hardware was available for verification. `detect()` checks for the manufacturer,
the three attributes and the `SetAttribute` method before it is selected.
No IOCTL codes, ACPI methods or registry charge keys were invented — see
[docs/backends.md](docs/backends.md).

## Limitations

- Real charge inhibition is **untested on hardware**. The Dell backend writes
  only through the documented BIOS WMI interface and verifies each write, but
  its effect on this model has not been observed.
- A forced process kill (`TerminateProcess`) cannot be intercepted; the backup
  in `config.ini` plus `--uninstall` is the recovery path.
- A BIOS administrator password is not supported; writes fail closed.
- Battery readings depend on `GetSystemPowerStatus`; if Windows reports an
  unknown level, the app holds off acting.
- Auto Stop needs 7 or more unplug events spanning at least 7 days before it
  predicts; until then it holds at the Level Stop value (or 80%).
- Percent selection uses fixed presets rather than free numeric entry.
- ANSI Win32 APIs are used, so non-ASCII characters in the `%APPDATA%` path are
  not supported.

## Decisions

Where the brief was ambiguous, the simplest option was chosen:

1. **Both build.bat and CMake** are provided to satisfy the two build requests.
2. **Level Start off** resumes charging as soon as the level falls below the
   active cap (no separate resume threshold).
3. **cap == 100 means "no limit"** — the app never issues an inhibit at 100%;
   an Auto Stop "charge to full" decision resumes a previously held charge.
4. **Auto Stop warm-up** requires at least 7 unplug events over at least 7 days.
5. **A hidden top-level window** is used (instead of a message-only window) so
   `WM_POWERBROADCAST` is received on AC changes.
6. **Dell thresholds are clamped** to Dell's documented 50–95 (start) and
   55–100 (stop) ranges, on top of the hard 20–100 rule; the app's default 15%
   start therefore becomes 50 on Dell hardware.
7. **With a real backend installed**, the BIOS handles Level Start/Stop
   hysteresis itself, so the app does not toggle modes on every sample.
8. **Presets** are used for percentages instead of a numeric input control.

## Layout

```
src/              app, tray, settings, battery, policy, autostop
src/backends/     backend interface, controller, null backend, vendor stub
tests/            hardware-free logic tests
docs/             auto-stop.md, backends.md, manual-test-checklist.md
```

## License

MIT — see [LICENSE](LICENSE).
