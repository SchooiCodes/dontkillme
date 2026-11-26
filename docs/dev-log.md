# Development write log (Dell Inspiron 15 3520)

Safety limits for this machine: only `CustomChargeStart` (50–95) and
`CustomChargeStop` (55–100); `stop - start >= 5` in every intermediate state;
test values 70–95 only; maximum 40 real writes. Original state is
`PrimaryBattChargeCfg=Custom`, `CustomChargeStart=75`, `CustomChargeStop=100`.

Originals saved to `%APPDATA%\DontKillMe\original-limits.json` before the first
write. Emergency recovery: `tools/recover.ps1`.

**Real writes used so far: 0 / 40.**

| # | Sequence | Before (start/stop) | After (start/stop) | Command / cause | Oracle confirmation |
| --- | --- | --- | --- | --- | --- |
| - | baseline (read only) | 75/100 | 75/100 | independent PowerShell read | Custom, 75, 100 |

Every test sequence ends with a restore to 75/100 and an independent PowerShell
read. The app's own read-back is never accepted as proof.
