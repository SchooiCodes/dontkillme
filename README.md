# Don't Kill Me

[![build](https://github.com/SchooiCodes/dontkillme/actions/workflows/build.yml/badge.svg)](https://github.com/SchooiCodes/dontkillme/actions/workflows/build.yml)
[![license: MIT](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)

A small Windows 10/11 tray app that stops your laptop battery from sitting at 100%.
On supported Dell laptops it sets the charge limit in the BIOS. On every other laptop
it tells you when to unplug and when to plug back in.

![Tray menu with the Level Start list open](docs/menu.png)

It is one `.exe` written in C11 against the Win32 API, with no other libraries and no
network access.

## Does it work on my laptop?

| Laptop | What you get |
| --- | --- |
| Dell Inspiron 15 3520 | Real charge limit, set through Dell's BIOS WMI interface. This is the development machine. |
| Other Dell laptops with the same BIOS settings | The app detects the interface and uses it, but nobody has tested other models yet. |
| Everything else | Notifications only. The app cannot stop the charge itself. |

To see what the app finds on yours, run `DontKillMe.exe --probe` from an administrator
terminal. It only reads.

> **Status of 0.5.0:** setting the limit was confirmed on the Inspiron 15 3520 by
> reading it back from the BIOS. Restoring was last confirmed with 0.4.x; see the
> [development log](docs/dev-log.md).

## Getting started

Download `DontKillMe.exe` from the
[latest release](https://github.com/SchooiCodes/dontkillme/releases/latest) and run it.
There is no installer, so put it in a folder where it can stay. The file is not
code-signed, so Windows SmartScreen may warn about it.

To build it yourself, you need [MinGW-w64](https://www.mingw-w64.org/)
(`gcc` and `windres`), for example from `scoop install mingw`.

```
git clone https://github.com/SchooiCodes/dontkillme
cd dontkillme
build.bat
DontKillMe.exe
```

Windows asks for administrator rights because the Dell BIOS interface requires them.
A battery icon appears in the tray, green when protection is on and grey when it is
off. Click it to open the menu.

**The app starts with protection on.** On a supported Dell it immediately sets the BIOS
limit to 85%. Your original BIOS setting is saved first.

## The menu

| Item | What it does |
| --- | --- |
| **Protection on** | Main switch. Turning it off restores your original BIOS limit. |
| **Level Stop** | Stop charging at this percentage. Default 85%. |
| **Level Start** | Start charging again at this percentage. Default 70%. |
| **Auto Stop** | Learns when you usually unplug and charges to 100% shortly before. Needs at least 7 unplugs over 7 days. [How it works](docs/auto-stop.md) |
| **Start with Windows** | Starts the app when you sign in. Off by default. |
| **Restore BIOS limit on exit** | Off by default, so the BIOS keeps the limit after you close the app. |

To spare the BIOS memory, the app writes at most 4 times a day. If you change the limit
more often than that, it saves your choice, tells you, and applies it the next day.

## Uninstall

Deleting the `.exe` does not undo the BIOS limit. Run this from an administrator
terminal first:

```
DontKillMe.exe --uninstall
```

It restores the original limit, then removes the startup task, settings and logs. If the
restore fails, it keeps the settings, because they hold the only copy of the original
limit.

## Command line

All commands need an administrator terminal. PowerShell does not wait for tray programs,
so the output can appear after the prompt; press Enter to get a clean prompt, or add
`| Out-Host` to make it wait.

| Command | Effect |
| --- | --- |
| `--probe` | Show the detected interface and current limit. Read-only. |
| `--apply <start> <stop>` | Set the limit and read it back (start 50–95, stop 55–100, at least 5 apart). |
| `--restore` | Restore the saved original limit. |
| `--uninstall` | Restore the limit and remove everything the app created. |
| `--autostart on\|off\|query` | Manage the startup task. |
| `--selftest [keep\|globaloff\|migrate]` | Developer test. **Writes to the BIOS.** |

Settings and logs are in `%APPDATA%\DontKillMe`.

## Limitations

- The app confirms that the BIOS accepted the limit. Whether charging really stops
  there is up to the laptop, so watch it once.
- If the BIOS has an administrator password, writes fail and the app switches to
  notifications only.
- If the app is killed, the BIOS keeps the last limit. Use `--restore`.
- `tools/recover.ps1` is an emergency script for the development machine. It writes that
  laptop's original values (75/100), not yours.

## Development

```
tests\run_tests.bat
```

runs twelve test programs. They use fakes, so they never touch the BIOS or your
settings. CMake works too:

```
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
ctest --test-dir build --output-on-failure
```

| Path | Contents |
| --- | --- |
| `src/` | Tray, settings, charge policy, Auto Stop, logging |
| `src/backends/` | Hardware interface: Dell WMI and notify-only |
| `tests/` | Hardware-free tests |
| `docs/` | [Auto Stop](docs/auto-stop.md), [backends](docs/backends.md), [manual checklist](docs/manual-test-checklist.md), [development log](docs/dev-log.md) |

Want your laptop supported? [docs/backends.md](docs/backends.md) explains how to add a
backend. It must use an interface the manufacturer documents, and it must be tested on
the real machine. If you try the app on another Dell, please open an issue with the
`--probe` output.

Changes are listed in the [changelog](CHANGELOG.md).

## License

[MIT](LICENSE)
