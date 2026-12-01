# HIL verification report template

Copy to hil-results/<UTC-campaign-id>/REPORT.md. Fill from evidence. Initial status for every unexecuted test is NOT RUN.

**Decision:** STM32F411CEU6 / BMI270 at 3,200 Hz gyro ODR. 1.6 kHz PID ____ . 1 kHz fallback ____ . State the tested board, workload and scope. Identify first blocker/failure and the evidence needed to resolve it.

| Run ID | Experiment/case | Profile | Repetition/load | Expected | Actual | Verdict | Evidence path |
|---|---|---|---|---|---|---|---|
| | Host baseline / board replay / closed-loop / physical sensor / fault injection | | | | | NOT RUN | |

## Required output bundle

- manifest.json: campaign/run IDs and UTC dates, board and sensor revisions, RTOS/controller commits and dirty patch hashes, firmware image hash, compiler/flags/FPU/ABI, clock frequency/resolution, periods/priorities, plant/config/fixture hashes, power and physical isolation evidence, trace method, clock synchronization error, test seed, operator and authorization reference.
- integration.patch and reproduce.md: exact build, board load/restore (if separately authorized), launch, injection, capture and analysis commands. Include test code and host plant version. List production vs HIL-only changes and the injection/sink boundaries.
- builds/: host and target logs, map/size, task priorities, measured stack margins, fixture inventory and historical failure comparison.
- runs/<id>/events.csv or lossless binary plus decoder: run_id, event_seq, event_type, source, sample_id, scheduled_us, capture_us, delivery_us, start_us, finish_us, handoff_us, expiry_us, nav_tick, fast_slot, status, abort, supervisor_permission, sink_accepted, rejection_reason, demand_id and four model-order demands. Document time domain for each field. Use null for unavailable timestamps. Include raw numeric sensor/command inputs, IDs, validity, four navigation references, estimated states and host truth in keyed streams. Report sequence gaps, dropped trace count and overflow. Preserve raw evidence before analysis.
- timing.csv: run/profile/task/load, expected and observed counts, units, median/p95/p99/max lateness, execution and capture-to-handoff time, minimum expiry margin, holds, skips, longest miss burst, faults and expired accepts. Include worst-event IDs. Separate intentional injections from nominal counts.
- comparisons.csv: run, channel/unit, tolerance, compared ticks, maximum absolute and RMS error, failure count, first mismatch tick/time, expected/actual. Attach the comparator and nonzero exit code on unexpected mismatch.
- closed_loop.csv: run, profile, seed, injected delays, commanded and actual duration, termination reason, RMS height/horizontal velocity errors, peak tilt, saturation fraction, abort count and verdict. Include trajectory and worst timing plots with labeled axes.
- faults.csv: injection, exact time/ID and magnitude, expected status and gate action, observed first detection/inhibit times, last accepted demand ID, reset/recovery behavior and verdict.
- sensors.md: BMI270 init status and register readback, actual bus and clock, FIFO overruns, capture interval distribution, filter delay, actual driver protocol, filters, ranges, mounting, units, sign/quality checks, measured biases, observed rates and capture-age evidence. Distinguish modeled, indirectly inferred and measured quantities.
- checksums.sha256: hashes of the binary, configuration, scripts, fixtures, traces and reports used for this decision.

## Findings to state explicitly

1. Which outputs were inhibited, how this was independently observed, and whether any physical transport was active.
2. Which code ran on the target; which data came from physical sensors, host simulation or virtual-time replay.
3. Worst measured latency and margin under each load, with trace coverage. List unexplained losses and any instrumentation limitation.
4. All unexpected mismatches, including whether the historical extreme-case failure reproduced or changed. Give a minimal reproducible case for each new failure.
5. Verified channel/axis conventions and remaining mechanical, ESC, calibration or aircraft-model uncertainties. A bench sink cannot establish physical thrust or spin.
6. Profile-specific recommendation, open defects and what must be retested. Give separate verdicts for functional replay, real-time scheduling, gate behavior, closed-loop performance and real sensor checks.
