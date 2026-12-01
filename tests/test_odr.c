#include "flight_gyro.h"
#include <assert.h>
#include <math.h>
static void check(unsigned hz, RateProfile profile){
    GyroContext c;
    assert(flight_gyro_reset_odr(&c,profile,hz));
    const float w[]={1,-2,3};
    for(unsigned k=0;k<100;k++){
        assert(flight_gyro_push(&c,(uint64_t)k*1000000/hz,w));
        assert(fabsf(c.latest.body_rad_s[1]+2)<1e-4f);
    }
    assert(!flight_gyro_push(&c,c.last_us+c.max_interval_us+1,w));
    assert(c.fault && !c.latest.valid);
}
int main(void){
    GyroContext a,b;
    check(1000,RATE_1KHZ);check(3200,RATE_1600HZ);check(4000,RATE_2KHZ);check(8000,RATE_4KHZ);
    assert(!flight_gyro_reset_odr(&a,RATE_2KHZ,1000));
    assert(!flight_gyro_reset_odr(&a,RATE_1KHZ,0));
    assert(flight_gyro_reset_odr(&a,RATE_1KHZ,2000));
    assert(flight_gyro_reset_odr(&b,RATE_1KHZ,4000));
    assert(a.coefficients[0][0]>b.coefficients[0][0]);
    return 0;
}
