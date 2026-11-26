# Development write log (Dell Inspiron 15 3520)

Safety limits for this machine: only `CustomChargeStart` (50–95) and
`CustomChargeStop` (55–100); `stop - start >= 5` in every intermediate state;
test values 70–95 only; maximum 40 real writes. Original state is
`PrimaryBattChargeCfg=Custom`, `CustomChargeStart=75`, `CustomChargeStop=100`.

Originals saved to `%APPDATA%\DontKillMe\original-limits.json` before the first
write. Emergency recovery: `tools/recover.ps1`.

**Real writes used so far: 12 / 40.**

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

No-op invocations (a repeated `--apply 72 82`, a repeated `--restore`) performed
zero firmware writes and are not counted. Every intermediate state maintained
`stop - start >= 5`. Every sequence ended with an independent PowerShell read
showing 75/100.
