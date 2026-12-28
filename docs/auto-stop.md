# Auto Stop

Auto Stop is a deterministic, local-only heuristic. It has no network access and
uses no machine-learning library.

## Data collected

The app checks the battery every 60 seconds. It appends a line to
`%APPDATA%\DontKillMe\activity.log` when something changes, plus a `SAMPLE` line
every 12 minutes:

```
2026-11-16T08:00:00 pct=85 ac=1 ev=SAMPLE
2026-11-16T17:32:00 pct=84 ac=0 ev=UNPLUG
2026-11-17T09:10:00 pct=30 ac=1 ev=PLUG
```

Nothing is logged while protection is off.
`pct` is the battery percentage; `ac=1` means the adapter is online.

## Histogram

On startup (and when an unplug is observed) the log is parsed into a
7 x 24 histogram of unplug counts, indexed by weekday (0 = Sunday) and local
hour. Only `UNPLUG` events increment the histogram; `SAMPLE` and `PLUG` lines
are ignored. Timestamps are converted to an epoch value using a pure
civil-date algorithm, so log parsing does not depend on the machine timezone.

## Prediction

`dkn_autostop_predict()` applies these rules, in order:

1. **Not enough data.** Fewer than 7 unplug events, or a history spanning less
   than 7 days, means "not ready". The policy then falls back to the Level
   Stop value, or 80% if Level Stop is off. This is the required warm-up
   behaviour.
2. **Pick the habitual hour.** Find the hour with the most unplugs for the
   current weekday (smallest hour wins ties). If the current weekday has no
   samples, use the busiest hour across the whole week.
3. **Decide.** Let `delta = (habitual_hour - current_hour + 24) mod 24`. If
   `delta <= 2`, an unplug is considered expected within about two hours and
   charging is allowed toward 100%. Otherwise the cap stays at the Level Stop
   value (or 80% when Level Stop is off).

The 2-hour window is a fixed constant in `src/autostop.c`.

## Firmware write budget (real Dell backend only)

BIOS attribute writes go to firmware NVRAM, so Auto Stop throttles them:

- The thresholds are written only when the start or stop target differs from the
  last written value by **at least 5 percentage points**. A smaller difference
  is ignored until it accumulates.
- At most **4 writes per day** (local-day boundary from the epoch clock); the
  counter resets at the start of the next day.
- Every attempted write is logged to `activity.log` as an
  `ev=BIOS_WRITE attempted_start=<start> attempted_stop=<stop> ... ok=<0|1>` line, including failures.
- If the BIOS is already in `Custom` mode, the mode is not rewritten.

The target does not depend on whether AC is connected, so plugging and unplugging
costs no writes. When the cap is lifted to 100, the start threshold is raised to 95;
otherwise the BIOS would not resume charging above the old start level.

The same budget applies to manual changes; a balloon says when one has to wait. `src/write_policy.c`
holds the pure decision logic and `tests/test_write_policy.c` verifies it.

## Known limitations

- The prediction uses the *most frequent* hour, not a full distribution; a
  habit that varies a lot is approximated by its single busiest hour.
- Charging to 100% is only allowed two hours ahead; on a slow charger the
  battery may not reach 100% before the predicted unplug.
- Clock changes and travel between timezones can distort the histogram because
  hours are recorded in local time.
- The log rotates at 512 KB and keeps three older files; older habits are forgotten.
