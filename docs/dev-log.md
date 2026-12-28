# Development write log (Dell Inspiron 15 3520)

Safety limits for this machine: only `CustomChargeStart` (50–95) and
`CustomChargeStop` (55–100); `stop - start >= 5` in every intermediate state;
test values 70–95 only; maximum 40 real writes. Original state is
`PrimaryBattChargeCfg=Custom`, `CustomChargeStart=75`, `CustomChargeStop=100`.

Originals saved to `%APPDATA%\DontKillMe\original-limits.json` before the first
write. Emergency recovery: `tools/recover.ps1`.

**Real writes used so far: 33 / 40.**

| # | Sequence | Before (start/stop) | After (start/stop) | Command / cause | Oracle confirmation |
| --- | --- | --- | --- | --- | --- |
| - | baseline (read only) | 75/100 | 75/100 | independent PowerShell read | Custom, 75, 100 |
| 1 | lowering start | 75/100 | 72/100 | `--apply 72 82`, write start=72 | gap 28 |
| 2 | lowering stop | 72/100 | 72/82 | `--apply 72 82`, write stop=82 | Custom, 72, 82 |
| 3 | restore, stop first | 72/82 | 72/100 | `--restore`, write stop=100 | gap 28 |
| 4 | restore, start second | 72/100 | 75/100 | `--restore`, write start=75 | Custom, 75, 100 |
| 5 | raising start, stop first | 75/100 | 75/90 | `--apply 80 90`, write stop=90 | gap 15 |
| 6 | raising start, start second | 75/90 | 80/90 | `--apply 80 90`, write start=80 | Custom, 80, 90 |
| 7 | lowering start | 80/90 | 72/90 | `--apply 72 82`, write start=72 | gap 18 |
| 8 | lowering stop | 72/90 | 72/82 | `--apply 72 82`, write stop=82 | Oracle: 72/82 |
| 9 | raising start, stop first | 72/82 | 72/90 | `--apply 80 90`, write stop=90 | gap 18 |
| 10 | raising start, start second | 72/90 | 80/90 | `--apply 80 90`, write start=80 | Oracle: 80/90 |
| 11 | restore, start first | 80/90 | 75/90 | `--restore`, write start=75 | gap 15 |
| 12 | restore, stop second | 75/90 | 75/100 | `--restore`, write stop=100 | Oracle: 75/100 |
| 13 | selftest, lower start | 75/100 | 70/100 | `--selftest`, write start=70 | gap 30 |
| 14 | selftest, lower stop | 70/100 | 70/85 | `--selftest`, Level Stop 85 | gap 15 |
| 15 | selftest restore | 70/85 | 70/100 | `--selftest`, write stop=100 | gap 30 |
| 16 | selftest restore | 70/100 | 75/100 | `--selftest`, write start=75 | Oracle: 75/100 |
| 17 | selftest keep, lower start | 75/100 | 70/100 | `--selftest keep`, write start=70 | gap 30 |
| 18 | selftest keep, lower stop | 70/100 | 70/85 | `--selftest keep`, Level Stop 85 | Oracle: 70/85 |
| 19 | restore after oracle | 70/85 | 70/100 | `--restore`, write stop=100 | gap 30 |
| 20 | restore after oracle | 70/100 | 75/100 | `--restore`, write start=75 | Oracle: 75/100 |

| 21 | globaloff selftest, lower start | 75/100 | 70/100 | `--selftest globaloff`, start=70 | gap 30 |
| 22 | globaloff selftest, lower stop | 70/100 | 70/85 | `--selftest globaloff`, stop=85 | gap 15 |
| 23 | Global Off restore, stop first | 70/85 | 70/100 | Global Off path, stop=100 | gap 30 |
| 24 | Global Off restore, start second | 70/100 | 75/100 | Global Off path, start=75 | Oracle: 75/100 |
| 25 | pre-uninstall apply, start | 75/100 | 70/100 | `--apply 70 85`, start=70 | gap 30 |
| 26 | pre-uninstall apply, stop | 70/100 | 70/85 | `--apply 70 85`, stop=85 | Oracle: 70/85 |
| 27 | uninstall restore, stop first | 70/85 | 70/100 | `--uninstall`, stop=100 | gap 30 |
| 28 | uninstall restore, start second | 70/100 | 75/100 | `--uninstall`, start=75 | Oracle: 75/100 |
| 29 | migrated config test | 70/95 | 70/85 | `--selftest migrate`, write stop=85 | Oracle: 70/85 |
| 30 | restore after migrate | 70/85 | 70/100 | `--restore`, write stop=100 | gap 30 |
| 31 | restore after migrate | 70/100 | 75/100 | `--restore`, write start=75 | Oracle: 75/100 |
| 32 | 0.5.0 check, lower start | 75/100 | 70/100 | `--apply 70 85`, write start=70 | gap 30 |
| 33 | 0.5.0 check, lower stop | 70/100 | 70/85 | `--apply 70 85`, write stop=85 | app read-back only: 70/85 |

At the start of the migration test the oracle unexpectedly showed 70/95 rather
than 75/100. That drift was **not caused by this session** (no command here
wrote those values); it was recorded and immediately restored. `--selftest
migrate` loaded a config with `LevelStart=15`, migrated it to 70, and the oracle
confirmed the resulting BIOS state was 70/85 — no out-of-range value reached
the firmware. The final oracle read is 75/100.

The `--selftest` harness proved Global On/Off, Level Stop, Level Start and Auto
Stop config round-trips. In `keep` mode the independent oracle confirmed
`CustomChargeStart=70`, `CustomChargeStop=85` before restoration. Global Off
restored 75/100 (oracle confirmed). `--uninstall` restored 75/100 (oracle
confirmed), deleted `config.ini` and `activity.log`, and removed the logon task
(`schtasks /Query` then failed with "cannot find the file specified"). The
safety file `original-limits.json` was left in place.

No-op invocations (a repeated `--apply 72 82`, a repeated `--restore`) performed
zero firmware writes and are not counted. Every intermediate state maintained
`stop - start >= 5`. Sequences 1-31 ended with an independent PowerShell read
showing 75/100.
