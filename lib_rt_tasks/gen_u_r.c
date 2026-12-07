#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "rt_tasks.h"

#define SMALL_ALPHA 1e-6

// (h) Pose controller, eq. (12) and (13): u_r1 and u_r2 from e, psi and alpha.
// Period: 10 ms.
void *gen_u_r(void *data_t_u_r){
    Gen_u_r *data_u_r = (Gen_u_r *)data_t_u_r;

    struct timespec next_activation;
    next_activation.tv_sec = data_u_r->timer_init.tv_sec;
    next_activation.tv_nsec = data_u_r->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_u_r->timer_init);
    int64_t next_activation_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    double e;
    double psi;
    double alpha;
    double sin_alpha;
    double cos_alpha;
    double sinc_alpha; // sin(alpha) / alpha
    double u_r[2];

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation);
    if(ret_clk_n != 0){
        fprintf(stderr, "gen_u_r: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("gen_u_r: clock_gettime");
            return (void *)(intptr_t)1;
        }

//***************************Critical************************************************
        if(cs_enter(&data_u_r->cs_polar->sem_polar, CEIL_POLAR, &old_sched) == -1){
            perror("gen_u_r: cs_enter cs_polar");
            return (void *)(intptr_t)1;
        }
        e = data_u_r->cs_polar->e;
        psi = data_u_r->cs_polar->psi;
        alpha = data_u_r->cs_polar->alpha;
        if(cs_exit(&data_u_r->cs_polar->sem_polar, &old_sched) == -1){
            perror("gen_u_r: cs_exit cs_polar");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        sin_alpha = sin(alpha);
        cos_alpha = cos(alpha);
        // sin(alpha)/alpha -> 1 when alpha -> 0 (avoid the division by zero)
        if(fabs(alpha) < SMALL_ALPHA){
            sinc_alpha = 1.0;
        }
        else{
            sinc_alpha = sin_alpha / alpha;
        }

        /* eq. (12) and (13) */
        u_r[0] = -GAMMA_1 * e * cos_alpha;
        u_r[1] = -GAMMA_2 * alpha - GAMMA_1 * cos_alpha * sin_alpha
                 + GAMMA_1 * (LAMBDA_3 / LAMBDA_2) * cos_alpha * sinc_alpha * psi;

//***************************Critical************************************************
        if(cs_enter(&data_u_r->cs_u_r->sem_u_r, CEIL_U_R, &old_sched) == -1){
            perror("gen_u_r: cs_enter cs_u_r");
            return (void *)(intptr_t)1;
        }
        data_u_r->cs_u_r->u_r[0] = u_r[0];
        data_u_r->cs_u_r->u_r[1] = u_r[1];
        if(cs_exit(&data_u_r->cs_u_r->sem_u_r, &old_sched) == -1){
            perror("gen_u_r: cs_exit cs_u_r");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        if(timing_stop(&data_u_r->timing, next_activation_ns, &start_mono, &start_cpu) == -1){
            perror("gen_u_r: clock_gettime");
            return (void *)(intptr_t)1;
        }

        timespec_add_ns(&next_activation, T_U_R_NS);
        next_activation_ns = timespec_to_ns(next_activation);

        ret_clk_n = sleep_until(&next_activation);
        if(ret_clk_n != 0){
            fprintf(stderr, "gen_u_r: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_u_r->cs_end) == -1){
        perror("gen_u_r: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
