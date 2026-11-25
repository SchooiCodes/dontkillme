# Changelog

All notable changes to this project are documented here. This project follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) style and
[Semantic Versioning](https://semver.org/).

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
