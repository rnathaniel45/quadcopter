#include "flightNav.h"
#include "kernel_bridge.h"
static DW_flightNav_T state;
static RT_MODEL_flightNav_T model;
static float i_state[2], f_state[2];
void replay_reset(void){
    double u[20],y[27]; memset(&state,0,sizeof(state));memset(&model,0,sizeof(model));model.dwork=&state;
    flightNav_initialize(&model,u,y);memset(i_state,0,sizeof(i_state));memset(f_state,0,sizeof(f_state));
}
void replay_row(double u[20],double y[27],double split[4]){
    flightNav_step(&model,u,y);
    float r[4],w[3],d[4],i[2],f[2];
    for(int k=0;k<4;k++)split[k]=r[k]=(float)y[k];
    for(int k=0;k<3;k++)w[k]=(float)y[13+k];
    /* 5 ms compatibility oracle only, never the runtime fast cadence. */
    run_rate_kernel(r,w,.005f,i_state,f_state,d,i,f);
    memcpy(i_state,i,sizeof(i));memcpy(f_state,f,sizeof(f));
    for(int k=0;k<4;k++)y[k]=d[k];
}
