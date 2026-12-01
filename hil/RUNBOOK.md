# HIL and firmware integration handoff

Run this procedure from the controller repository alongside the actual firmware checkout. Deliver the integration patch, a repeatable harness, raw evidence and a completed [report](REPORT_TEMPLATE.md). This handoff authorizes preparation of a test procedure. The operator must separately authorize loading a specific firmware image onto a specific board. Physical arming, motor operation and flight are outside this procedure.

## 1. Establish the bench and baseline

1. Record the board revision, MCU, sensor identities, installed firmware, ESC configuration if readable, firmware/controller revisions and dirty diffs. Capture compiler version, CPU/FPU/ABI and math flags, optimization, clock tree, linker map and binary SHA256. Preserve the current configuration and establish a restore procedure before programming.
2. Remove propellers, physically isolate motor power or disconnect motors, and use the board's approved bench power arrangement. Replace the final motor transport with a capture-only sink downstream of the real eligibility/expiry gate. Verify independently that no actuator frames/pulses can reach motors during boot, reset, faults or normal running. Record the isolation and verification method. Stop if isolation cannot be demonstrated. Exercise permission transitions using synthetic test state only.
3. Inspect the actual scheduler, clocks, ISR/FIFO capture, driver units, sensor alignment, mailbox synchronization, supervisor and motor service. Record exact files/symbols, rates, priorities, interrupt load and ownership. Document which parts each injection point bypasses. Put test hooks behind a HIL-only build option and verify the ordinary build excludes the injection channel.
4. Build the untouched host baseline from repo root and keep stdout, stderr and exit codes:
   
       cmake -S . -B build-host -DMR_HOST_TESTS=ON -DCMAKE_BUILD_TYPE=Release
       cmake --build build-host --config Release
       ctest --test-dir build-host -C Release --output-on-failure

   Expect test_scheduler, test_rate, test_hover and test_odr. Use the repository README commands for kernel and compatibility replay. **Check fixture discovery first:** tests/replay.py can succeed with zero discovered inputs and expects data outside this standalone checkout. Obtain the matching seven original input/reference pairs if available, record their hashes, and require exactly seven cases with 2,801 rows each. Otherwise mark historical replay BLOCKED. The previous compatibility result is 6/7 with 3,061 estimator mismatches in saturation_release starting at tick 739. Preserve this failure separately; new failures must be investigated. Never count a host test or ARM compile as a board run.

## 2. Wire the controller into the existing firmware

Target the STM32F411CEU6 build and record the actual core and peripheral clocks. At the 100 MHz maximum, a 625 �s slot spans 62,500 core cycles shared by the entire workload. Measure navigation execution, ISR interference and the actual capture-to-handoff path. Confirm external ESC pins, timer channels, DMA assignments and independent output inhibition from the Black Pill wiring. Recheck board/IMU mounting, mass and center of gravity against the modeled assembly. [ST device specifications](https://www.st.com/en/microcontrollers-microprocessors/stm32f411ce.html)

Initialize the BMI270 using the driver's configuration upload and verify initialization status and register readback. Use the normal filtered gyro path at 3,200 Hz. Record the actual bus, clock, ranges, gyro and accelerometer ODRs, bandwidth settings, DRDY/FIFO mode and overrun count. An 800 Hz accelerometer gives four samples per 200 Hz navigation interval nominally. Accumulate gyro and accelerometer independently by capture time. Verify axis transforms and scales in both APIs, and measure filter delay separately from sample age. If the bus or driver cannot deliver the configured cadence, record the blocker and qualify a supported configuration using its actual ODR. [Bosch BMI270 datasheet, section 4.6](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf)

Use the library sources listed in CMakeLists.txt. Exclude host test mains. Keep generated sources intact. Build both the normal firmware and HIL image. Record flash, static RAM and measured task stack high-water marks under load. Give each context one owner at a stable address, serialize navigation resets, and transfer complete timestamped snapshots/references atomically. Exercise nonzero boot uptime, clock rollover extension and producer/consumer preemption.

| Path | Integration and check |
|---|---|
| Reset | Use flight_default_config, then flight_nav_reset, flight_gyro_reset_odr(&gyro, profile, 3200) (if using this filter), flight_rate_reset. Use one extended monotonic microsecond clock and common epoch. Establish the compiled initial state: level, stationary, relative yaw zero and 0.05 m initial height. Deliver a valid tick-zero reference before the first fast call. |
| IMU | Capture calibrated BMI270 specific force in m/s² and gyro in rad/s. Feed each 3.2 kHz body-axis gyro sample to flight_gyro_push in capture order, or document an equivalent upstream anti-alias filter feeding RateGyro. Test the chosen path. For navigation, supply interval-representative IMU in configured sensor axes. Check direction, gravity sign and capture timestamps independently of the model. |
| Flow/range | Decode actual MTF-02P protocol and quality bits. Verify rate, scale, axes, tilt and whether gyro compensation is already present. Use downward beam metres and the model's normalized flow convention. Preserve capture IDs/times on held packets. Count accepted corrections as well as received packets. |
| Navigation | Call flight_nav_step every 5,000 us with scheduled time, snapshot delivery time and an explicit height/N-E velocity command. Pass every result, including error or abort, through flight_rate_reference. Never silently reuse the previous successful reference after an error. |
| Fast task | Start with RATE_1600HZ. If needed, qualify RATE_1KHZ independently after reset. Call flight_rate_step once per serviced slot, using actual delivery time. Capture status, source timestamp, skipped slots, four demands and original expiry. |
| Motor service | Use normalized thrust in model order FL/FR/RR/RL, with spin CW/CCW/CW/CCW viewed from above. Verify the permutation against the board diagram and firmware, exercise each channel at the sink, and check the existing throttle conversion/mixer is applied exactly once. Record any unverified physical spin, thrust curve or ESC latency as unmeasured. At actual handoff check flight_demand_current AND the current supervisor gate. Monitor expiry independently if producers stall. Capture accept/reject, reason and time. |

## 3. Execute three distinct experiments

**A. Identical-input board replay.** Reset host and board for each case. Deliver identical ordered commands, sensor values, timestamps and profile to both. Record tick zero through the final tick, including flags, requested rates, estimates, normalized motors, holds and expiry. Compare by tick/sequence without interpolation. Use the numerical tolerances in tests/verify_fast.py and tests/replay.py for their respective channels; scale signed-motor absolute tolerance by 1/500 for normalized demand. Declare tolerances for any additional signals before running. Require exact event/status order and finite outputs. Save per-channel maximum absolute error, RMS, count and first differing tick/value. If using virtual time for this test, label it functional replay only.

**B. Real-time closed-loop HIL.** Run the controller and real RTOS on the target. Run the plant/virtual sensors on the host. Send only decoded measurements, timestamps and commands to the target. Drive the plant from the *target's gated capture-sink output*, including actual holds and measured transport delay. Preserve truth only on the host for scoring. Log the last accepted output ID used at every plant update. Verify causality with a tagged perturbation. Measure or bound host/target clock offset, drift, transport loss and backpressure; use target-clock differences for controller timings. If the transport cannot sustain real time, mark timing HIL BLOCKED and report lockstep separately.

For each profile reproduce tests/test_hover.c with the same initial conditions, 14 s commands, 0.4 rad/s roll impulse at 4 s and model parameters. Run nominal and combined injected-delay cases at least three times per profile. Score height RMS <=0.08 m and horizontal velocity vector-error RMS <=0.08 m/s over 4–5.5 and 12–14 s; maximum absolute roll/pitch <0.2618 rad; post-1 s fraction of time with any normalized motor outside [0.01,0.99] <=0.01. Require full duration, no unintended abort, expired output acceptance or missing evidence. Compare against the paired host run. Report divergence with time and cause. These gates apply to the nominal modeled aircraft.

**C. Real sensor bench checks.** Disable injection, keep the physical output isolated and capture actual driver data. With a known level orientation check approximately [0,0,-9.81] m/s² and near-zero gyro. Check signed roll/pitch/yaw by hand, ToF against measured distances and flow against known horizontal motion over a textured surface at two heights. Predeclare acceptable residuals using calibration uncertainty. Log calibration, timestamps, dropped frames and validity transitions. Separate measured driver latency from any inferred optical capture time. Report this as sensor evidence independently of closed-loop HIL.

## 4. Timing, faults and acceptance

Run nominal and representative worst expected RTOS load for each profile (include navigation coincidences, sensor IRQ/FIFO traffic, telemetry and logging). Record workload, duration and tick counts. As a minimum observation window, collect 60 s per workload/profile after startup. Record trace loss and instrumentation overhead. For each path compute entry lateness, execution time, response time, capture-to-handoff latency, expiry margin and consecutive misses; retain median, p95, p99 and worst. In uninjected runs require zero unintended skips, holds, faults, expiry violations and dropped trace records. Report observed worst case as a measurement, never a guaranteed WCET.

| Boundary | 1 kHz | 1.6 kHz | Expected result |
|---|---:|---:|---|
| Entry lateness | 500 us | 312 us | At limit allowed, +1 us faults |
| Age of new gyro at entry | 1000 us | 625 us | At limit allowed, +1 us faults |
| Scheduled-slot interval | 2000 us | 1250 us | One skipped slot allowed if all other checks pass |
| New-capture interval | 2500 us | 1563 us | Over limit faults |
| Handoff age | 2500 us | 1562 us | Exact expiry rejected |
| Navigation reference age | 5500 us | 5500 us | Exact limit faults |

Inject each boundary independently where reachable, setting other timestamps consistently. Reset between latched fault cases and log the first rejected tick. Use timestamp-driven replay for exact microsecond boundaries; also demonstrate the real gate under real scheduling load. In addition:

- Exercise fresh, duplicate, delayed, invalid, stale, future and reversed samples. A missing/duplicate fast observation can yield RATE_HELD only with a previous current demand; values and expiry must remain identical. A raw 8 kHz acquisition gap outside the supplied filter's 100–150 us window is a different fault. Inject nonfinite fresh valid gyro and verify rejection.
- Drop flow and range briefly, then beyond timeout. Check no repeated correction on held IDs, stale-flow response, abort forwarding and invalidation of queued outputs. Stop one navigation tick, issue a stale command and test a new epoch with pre-reset queued data.
- Pause the fast producer **while a valid demand is queued**. Continue running the motor service. At expiry there must be zero accepted demands, even with no further controller calls. Race an abort/disallow transition against a queued valid result. Verify immediate supersession. Log the independent stop/inhibit path.
- Under isolated synthetic permission, check per-channel ordering and sign rejection. With permission revoked require zero accepted demands. Treat any physical output, expired acceptance, ignored fault or unexplained clock discontinuity as an immediate stop/failure.
- Scope the conclusion per profile and workload. Issue an independent verdict for each tested profile. A controlled out-of-bound fault passes its negative test only when both detection and downstream inhibition match the expectation.

## 5. Return evidence

Use [the report template](REPORT_TEMPLATE.md) and return one folder per campaign. Include the firmware integration diff, harness/analysis sources, exact commands, build logs, raw trace files, configuration and calibration, hashes, numerical comparisons, closed-loop scores and timing distributions. Include failed and interrupted runs. Redact credentials. Report PASS, FAIL, BLOCKED or NOT RUN per test and profile. Missing measurements never count as passes. Explain which failure and integration surfaces remain untested before any subsequent flight decision.
