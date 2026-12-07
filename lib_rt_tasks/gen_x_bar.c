#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "rt_tasks.h"
#include "calculus.h"

// (f) Coordinate transformation, eq. (8): x_bar = R(theta_r) (x - x_r). Period: 10 ms.
void *gen_x_bar(void *data_t_x_bar){
    X_bar *data_x_bar = (X_bar *)data_t_x_bar;

    struct timespec next_activation;
    next_activation.tv_sec = data_x_bar->timer_init.tv_sec;
    next_activation.tv_nsec = data_x_bar->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_x_bar->timer_init);
    int64_t next_activation_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    double x[3];
    double x_r[3];
    double diff[3];
    double x_bar[3];
    double sin_theta_r;
    double cos_theta_r;

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation);
    if(ret_clk_n != 0){
        fprintf(stderr, "gen_x_bar: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("gen_x_bar: clock_gettime");
            return (void *)(intptr_t)1;
        }

//***************************Critical************************************************
        if(cs_enter(&data_x_bar->cs_x->sem_x, CEIL_X, &old_sched) == -1){
            perror("gen_x_bar: cs_enter cs_x");
            return (void *)(intptr_t)1;
        }
        x[0] = data_x_bar->cs_x->x[0];
        x[1] = data_x_bar->cs_x->x[1];
        x[2] = data_x_bar->cs_x->x[2];
        if(cs_exit(&data_x_bar->cs_x->sem_x, &old_sched) == -1){
            perror("gen_x_bar: cs_exit cs_x");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

//***************************Critical************************************************
        if(cs_enter(&data_x_bar->cs_x_r->sem_x_r, CEIL_X_R, &old_sched) == -1){
            perror("gen_x_bar: cs_enter cs_x_r");
            return (void *)(intptr_t)1;
        }
        x_r[0] = data_x_bar->cs_x_r->x_r[0];
        x_r[1] = data_x_bar->cs_x_r->x_r[1];
        x_r[2] = data_x_bar->cs_x_r->x_r[2];
        if(cs_exit(&data_x_bar->cs_x_r->sem_x_r, &old_sched) == -1){
            perror("gen_x_bar: cs_exit cs_x_r");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        /* eq. (8) */
        for(int i = 0; i < 3; i++){
            diff[i] = x[i] - x_r[i];
        }
        sin_theta_r = sin(x_r[2]);
        cos_theta_r = cos(x_r[2]);
        x_bar[0] = cos_theta_r * diff[0] + sin_theta_r * diff[1];
        x_bar[1] = -sin_theta_r * diff[0] + cos_theta_r * diff[1];
        x_bar[2] = wrap_angle(diff[2]); // theta - theta_r inside (-pi, pi]

//***************************Critical************************************************
        if(cs_enter(&data_x_bar->cs_x_bar->sem_x_bar, CEIL_X_BAR, &old_sched) == -1){
            perror("gen_x_bar: cs_enter cs_x_bar");
            return (void *)(intptr_t)1;
        }
        data_x_bar->cs_x_bar->x_bar[0] = x_bar[0];
        data_x_bar->cs_x_bar->x_bar[1] = x_bar[1];
        data_x_bar->cs_x_bar->x_bar[2] = x_bar[2];
        if(cs_exit(&data_x_bar->cs_x_bar->sem_x_bar, &old_sched) == -1){
            perror("gen_x_bar: cs_exit cs_x_bar");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        if(timing_stop(&data_x_bar->timing, next_activation_ns, &start_mono, &start_cpu) == -1){
            perror("gen_x_bar: clock_gettime");
            return (void *)(intptr_t)1;
        }

        timespec_add_ns(&next_activation, T_X_BAR_NS);
        next_activation_ns = timespec_to_ns(next_activation);

        ret_clk_n = sleep_until(&next_activation);
        if(ret_clk_n != 0){
            fprintf(stderr, "gen_x_bar: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_x_bar->cs_end) == -1){
        perror("gen_x_bar: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
