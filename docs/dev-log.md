# Development write log (Dell Inspiron 15 3520)

Safety limits for this machine: only `CustomChargeStart` (50–95) and
`CustomChargeStop` (55–100); `stop - start >= 5` in every intermediate state;
test values 70–95 only; maximum 40 real writes. Original state is
`PrimaryBattChargeCfg=Custom`, `CustomChargeStart=75`, `CustomChargeStop=100`.

Originals saved to `%APPDATA%\DontKillMe\original-limits.json` before the first
write. Emergency recovery: `tools/recover.ps1`.

**Real writes used so far: 4 / 40.**

| # | Sequence | Before (start/stop) | After (start/stop) | Command / cause | Oracle confirmation |
| --- | --- | --- | --- | --- | --- |
| - | baseline (read only) | 75/100 | 75/100 | independent PowerShell read | Custom, 75, 100 |
| 1 | lowering start | 75/100 | 72/100 | `--apply 72 82`, write CustomChargeStart=72 | gap 28 |
| 2 | lowering stop | 72/100 | 72/82 | `--apply 72 82`, write CustomChargeStop=82 | Custom, 72, 82 |
| 3 | restore (stop first) | 72/82 | 72/100 | `--restore`, write CustomChargeStop=100 | gap 100-72=28 |
| 4 | restore (start second) | 72/100 | 75/100 | `--restore`, write CustomChargeStart=75 | Custom, 75, 100 |

A second `--restore` was a harmless no-op (`Before: 75/100`, `After: 75/100`);
the oracle still showed 75/100.

A second `--apply 72 82` was a harmless no-op (no firmware writes): its own
output showed `Before: 72/82` and `After: 72/82`, and the oracle confirmed 72/82.
The first invocation's console output was lost by the command harness, but its
writes were confirmed by the oracle read.

Every test sequence ends with a restore to 75/100 and an independent PowerShell
read. The app's own read-back is never accepted as proof.
