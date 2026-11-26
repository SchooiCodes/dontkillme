# Changelog

All notable changes to this project are documented here. This project follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) style and
[Semantic Versioning](https://semver.org/).

## [0.4.0] - 2026-11-27

### Verified on hardware

- `--apply 72 82`, `--apply 80 90` and `--apply 70 85` write the Dell BIOS
  values; independent PowerShell reads confirmed each result.
- `--restore` returns to Custom/75/100 and is idempotent. Global Off,
  `--uninstall` and `--selftest` restore paths confirmed by the same oracle.
- `Start with Windows` create/query/delete verified with `schtasks /Query`.
- Both write orders (lowering and raising the start threshold) confirmed with
  the 5-point gap maintained in every intermediate state.

### Added / Changed

- `--selftest`, `--selftest keep`, `--selftest globaloff` and `--autostart`
  headless test modes.
- Mock-clock Auto Stop write-throttle tests.
- `tools/recover.ps1` and `docs/dev-log.md` with the full 28-write audit trail.
- README status updated to reflect hardware verification.

## [0.3.1] - 2026-11-26

### Fixed

- `SetAttribute` now executes on the `BIOSAttributeInterface` instance path
  instead of the class path, with BSTR string values and an empty UInt8
  SAFEARRAY handle.
- Failures report raw HRESULT, ReturnValue and Status in hex and decimal; only
  documented Status 3 is described as a possible BIOS password.
- Threshold writes keep the 5-point gap after each step and are read back after
  every individual write.

## [0.3.0] - 2026-11-26

### Added / Changed

- `requireAdministrator` manifest; Dell detection now succeeds elevated after
  fixing WMI locator activation (`CLSCTX_INPROC_SERVER`).
- Optional `Start with Windows` logon task (highest privileges, off by default,
  removed by `--uninstall`).
- Exit no longer restores the BIOS limit; opt in with the new
  `Restore BIOS limit on exit` tray item. Global Off, `--restore` and
  `--uninstall` still restore.
- `--apply <start> <stop>` validated write/read-back CLI; denied BIOS writes
  fail closed with a clear message and fall back to notify-only.
- Auto Stop firmware write budget (>=5 point change, <=4 writes/day) with
  `ev=BIOS_WRITE` logging.
- `test_write_policy` harness and an exact hardware test order in
  `docs/manual-test-checklist.md`.

## [0.2.0] - 2026-11-25

### Added

- Dell Inspiron 15 3520 backend using Dell's documented BIOS WMI attributes,
  with read-only detection, threshold validation, write read-back verification
  and a fallback to notify-only.
- `--probe` read-only CLI and `--uninstall` restore-and-clean CLI.
- Save-and-restore of the original charge limit on Global Off, normal exit,
  unhandled exception and uninstall.
- Wide (Unicode) Win32 APIs for settings, logging and the tray UI.
- `test_restore` hardware-free harness for the restore paths.
- `docs/manual-test-checklist.md` for verification on real hardware.

### Notes

- The Dell backend has **not** been tested on real hardware. See
  [docs/backends.md](docs/backends.md) for the sources and the fail-closed design.

## [0.1.0] - 2026-11-25

### Added

- Tray icon with right-click menu, persistent settings and Exit (global toggle).
- Battery reading through `GetSystemPowerStatus` and a hardware-free
  `ChargeController` backend interface with a notify-only fallback.
- Level Stop threshold with tray balloon guidance.
- Level Start threshold with enforced `Y < X` and persisted configuration.
- Auto Stop usage logger, weekday/hour unplug histogram and deterministic
  predictor, wired into the tray menu.
- Hardware-free test harnesses for policy decisions, Auto Stop prediction and
  config persistence.
- Documentation: README, backends guide and Auto Stop guide.

### Notes

- No real vendor charge-control backend is included or verified. The vendor
  backend is an inert, clearly marked stub.
