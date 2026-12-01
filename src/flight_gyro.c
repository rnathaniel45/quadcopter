#include "flight_gyro.h"
#include <math.h>
#include <string.h>
bool flight_gyro_reset(GyroContext *c,RateProfile profile){
    return flight_gyro_reset_odr(c,profile,8000);
}
bool flight_gyro_reset_odr(GyroContext *c,RateProfile profile,unsigned gyro_hz){
    if(!c)return false;
    memset(c,0,sizeof(*c));
    if(profile!=RATE_1KHZ && profile!=RATE_1600HZ &&
       profile!=RATE_2KHZ && profile!=RATE_4KHZ)return false;
    if(gyro_hz<(unsigned)profile || gyro_hz>8000)return false;
    /* Integer capture timestamps, including fractional periods such as 312.5 us. */
    c->min_interval_us=(800000u+gyro_hz-1)/gyro_hz;
    c->max_interval_us=1200000u/gyro_hz;
    /* Butterworth fourth order, fc = 0.20 * PID rate, fs = physical gyro ODR. */
    const float q[2]={0.5411961f,1.3065630f};
    float w=6.283185307f*.20f*(float)profile/(float)gyro_hz;
    for(int j=0;j<2;j++){
        float a=sinf(w)/(2*q[j]), b=(1-cosf(w))/(2*(1+a));
        float *k=c->coefficients[j];
        k[0]=b;k[1]=2*b;k[2]=b;k[3]=-2*cosf(w)/(1+a);k[4]=(1-a)/(1+a);
    }
    return true;
}
bool flight_gyro_push(GyroContext *c,uint64_t t,const float rate[3]){
    if(!c||!c->min_interval_us||c->fault)return false;
    if(!rate||(c->started&&(t<=c->last_us||t-c->last_us<c->min_interval_us||t-c->last_us>c->max_interval_us)))goto bad;
    for(int i=0;i<3;i++)if(!isfinite(rate[i])||fabsf(rate[i])>10.f)goto bad;
    for(int i=0;i<3;i++){
        float x=rate[i];
        for(int j=0;j<2;j++){
            float *k=c->coefficients[j],*z=c->z[j][i];
            if(!c->started){z[0]=(1-k[0])*x;z[1]=(k[2]-k[4])*x;}
            float y=k[0]*x+z[0];z[0]=k[1]*x-k[3]*y+z[1];z[1]=k[2]*x-k[4]*y;x=y;
        }
        c->latest.body_rad_s[i]=x;
    }
    c->started=true;c->last_us=t;c->latest.valid=true;c->latest.capture_us=t;return true;
bad:
    c->fault=true;c->latest.valid=false;return false;
}
