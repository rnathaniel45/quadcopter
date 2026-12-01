#ifndef FLIGHT_GYRO_H
#define FLIGHT_GYRO_H
#include "flight_rate.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Optional configurable-rate input filter, two cascaded two-pole sections. */
typedef struct {
    float coefficients[2][5], z[2][3][2];
    uint64_t last_us;
    bool started, fault;
    uint32_t min_interval_us, max_interval_us;
    RateGyro latest;
} GyroContext;
/* Use the configured physical gyro ODR; zero/unsupported rates are rejected. */
bool flight_gyro_reset_odr(GyroContext *ctx, RateProfile profile, unsigned gyro_hz);
/* Legacy 8000 Hz acquisition only. */
bool flight_gyro_reset(GyroContext *ctx,RateProfile profile);
bool flight_gyro_push(GyroContext *ctx,uint64_t capture_us,const float calibrated_body_rad_s[3]);
#ifdef __cplusplus
}
#endif
#endif
