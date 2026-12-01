# Multirate controller for a caller-owned scheduler

For target integration and hardware-in-the-loop verification, follow the [HIL runbook](hil/RUNBOOK.md) and deliver the [verification report and evidence bundle](hil/REPORT_TEMPLATE.md).

The current target is the STM32F411CEU6 Black Pill with a BMI270. Start HIL with a 3,200 Hz gyro and `RATE_1600HZ` (625 µs). This gives two gyro observations per rate update and eight rate updates per 5 ms navigation tick. If the F411 misses deadlines under load, reset into `RATE_1KHZ` and repeat qualification with the same 3,200 Hz gyro; measure the varying capture age at this noninteger sampling ratio. Select the profile once at reset. The 2 and 4 kHz profiles remain available for other configurations. The previous single-rate library lives separately in ../integration. Choose one library per executable because the navigation API shares some utility symbols with that implementation.

## Scheduler contract

Use one monotonic extended uint64 microsecond clock and one common epoch. Keep contexts at stable addresses. Serialize navigation resets across instances. The library performs no hardware access, waiting, allocation or application arming.

1. Initialize FlightConfig with flight_default_config. Set epoch_us and acknowledge compiled initial conditions after establishing level attitude, relative yaw zero and stationary height 0.05 m. Call flight_nav_reset, flight_gyro_reset_odr(&gyro, profile, 3200) and flight_rate_reset. Check each return.
2. At gyro acquisition, call flight_gyro_push with capture time and calibrated body-axis p,q,r in rad/s. Configure the optional fourth-order Butterworth filter with the actual gyro output data rate (ODR). At 3,200 Hz it accepts capture intervals of 250–375 µs, including alternating 312/313 µs timestamps. Its provisional cutoff is 320 Hz for the 1,600 Hz loop and 200 Hz for the 1,000 Hz loop. The legacy flight_gyro_reset entry assumes 8 kHz. Recompile callers because GyroContext changed size. A FIFO batch may be processed using individual capture times. A raw acquisition gap faults this filter; bounded PID scheduling gaps assume acquisition continues independently. An already filtered, anti-aliased gyro source can directly supply RateGyro. Do not filter twice. The modeled range is Â±10 rad/s.
3. Every 5000 us starting at the epoch, call flight_nav_step with the scheduled and actual snapshot-delivery times, FlightSnapshot, and FlightCommand. Provide interval-representative IMU samples in configured sensor axes (average or appropriately filter/decimate), plus held flow/range with actual capture IDs, times and validity. The nominal MTF update is 50 Hz. Supply live height and N/E velocity or hold commands. The slow model still integrates at 5 ms and cannot skip a navigation tick. It retains the original command-age, IMU, freshness and abort semantics.
4. Publish the complete navigation result and its *scheduled* timestamp. The fast-task owner calls flight_rate_reference once per new result, including errors/abort. The four internal references are collective Fz, yaw torque before gyro damping, desired pitch rate and desired roll rate. Navigation diagnostics are available in NavResult.controller; only RateDemand contains usable motor demand. Use a coherent mailbox or equivalent for cross-task transfer. Never mutate the same context concurrently. A new navigation result can arrive between fast ticks; the previous one expires at 5500 us. At startup supply the tick-zero reference before the first fast step. Do not block gyro acquisition or the fast task on navigation computation.
5. At each fast slot call flight_rate_step with its scheduled timestamp, actual delivery timestamp and latest filtered body gyro (or NULL if transiently unavailable). RATE_UPDATED contains four normalized thrust demands in front-left, front-right, rear-right, rear-left order. RATE_HELD retains the prior demand/expiry and freezes PID state. RATE_FAULT invalidates output and latches until explicit reset. RATE_INVALID indicates an invalid pointer. No output is a physical stop/disarm instruction. The fast kernel uses sample capture intervals for its integral and filtered derivative state, and performs a single update on recovery.
6. At motor-service handoff call flight_demand_current with the actual handoff time and last status. Check application arming/fault state as well. Enforce expiry independently if the controller stops being called. An abort or latched fault immediately supersedes any previously published demand. The service owns channel permutation, calibrated thrust-to-ESC conversion, transport and physical failure action. Only handoff time is observable here; account for ESC transport/actuation latency separately.

The exact runtime checks below are provisional engineering limits, not measured safe flight limits.

| Limit (µs) | 1 kHz | 1.6 kHz | 2 kHz | 4 kHz |
|---|---:|---:|---:|---:|
| Latest allowed entry relative to scheduled slot | 500 | 312 | 250 | 125 |
| Max new gyro age at call | 1000 | 625 | 500 | 250 |
| Max scheduled interval | 2000 | 1250 | 1000 | 500 |
| Max interval between accepted new captures | 2500 | 1563 | 1250 | 625 |
| Demand expires after original capture | 2500 | 1562 | 1250 | 625 |

Bounds apply simultaneously. Duplicate gyro or a missing observation may hold only while the original demand is current. Out-of-order/future samples, nonfinite values flagged valid, stale new samples and excessive gaps fault. A skipped slot and jitter cannot be added indefinitely. A reset starts a new epoch and clears integrators/filter memory. Aircraft-level policy must decide if initialization is appropriate. There is no validated airspeed limit or arbitrary-delay stability guarantee.

## Build, tests and regeneration

For embedding, copy CMakeLists.txt, include/, src/, generated/ and NOTICE.md and link multirate_controller. The source list in CMake is explicit; only flightNav.c and rate_kernel.c are compiled from generated/. Preserve support headers. Default target is library-only. The split navigation and rate kernels were generated by Simulink Coder and MATLAB Coder R2026b. The gyro filter, time checks, and state ownership are portable C11. See tests/test_hover.c and tests/test_scheduler.c for executed caller examples.

    cmake -S . -B host -G "MinGW Makefiles" -DCMAKE_C_COMPILER=gcc -DMR_HOST_TESTS=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build host
    ctest --test-dir host -V

From the microdrone_work MATLAB directory add multirate/model to the path and run build_nav, build_rate, verify_nav, verify_fast. The scripts use the existing integration/ and adaptation/ source. build_rate resolves the nominal model PID gains and mixer matrix; current filter coefficient, yaw damping, thrust scaling and saturation are explicit in rate_kernel.m. Recheck all these constants after changing the aircraft, filters, gains, or sample timing. model/derive_nav.py derives the slow adapter from the original. Never manually patch generated C.

Host verification (GCC 14.2, x86-64):

- Scheduler test: 14 s of live explicit-command operation, isolated hold, expiry boundary and excess-gap fault.
- Reduced roll dynamics: 1 rad/s impulse, provisional inertia and 20 ms motor lag. Each profile tested on time, with an isolated skipped slot, a missing observation, delivery jitter, 125 us older samples, 250 us motor-output delay, and all combined. Peak combined roll angle below 0.026 rad. All recovery limits passed.
- Independent near-hover rigid-body simulation: the original 2 and 4 kHz profiles completed the 14 s takeoff/height step/lateral pulse with a 0.4 rad/s roll disturbance, nominal and combined timing injections. Height RMS 0.02593 m, horizontal velocity RMS 0.01004â€“0.01006 m/s; peak tilt under 1.24 degrees. No post-startup saturation. The combined run periodically skipped one slot, held on another, delayed some samples by 125 us, added up to one quarter period of scheduler jitter, and delayed motor application by 250 us. This simplified simulation uses ideal sensors, nominal parameters, modeled ground support and modeled motor lag. It is separate from the previous original-airframe simulation.
- Normal-mode flightNav nominal replay vs generated navigation: maximum absolute difference across 2801 ticks 5.56e-16 or less. MATLAB rate kernel vs C for two 2048-step series including doubled capture intervals and large rate inputs: zero maximum motor difference.
- Recombining the split components at 5 ms **for compatibility testing only** reproduces the prior suite outcome: 6/7 pass, retained extreme case 3061 failing estimator values beginning tick 739. No tolerance was widened. replay_results.json contains counts by channel. The extreme case is not counted as passing.
- The 1 and 1.6 kHz hover tests use a 3,200 Hz synthetic gyro. The other hover profiles use an 8 kHz synthetic gyro.
- Timing profiles have not been executed on ARM. Loop-entry/output expiration checks cannot measure actual gyro filter group delay, execution latency after handoff, mechanical response, or RTOS worst-case utilization. Measure all on the target before choosing the faster profile. No hardware operations performed.

To reproduce compatibility and kernel comparisons in the project workspace:

    gcc -std=c11 -O2 -ffp-contract=off -shared -Igenerated -Isrc generated/flightNav.c generated/rate_kernel.c src/kernel_bridge.c tests/replay_bridge.c -o host/replay.dll
    python tests/verify_fast.py host/replay.dll
    python tests/replay.py host/replay.dll

The last command exits nonzero for the retained stress failure. Its original input/reference fixtures live in ../integration/results.
