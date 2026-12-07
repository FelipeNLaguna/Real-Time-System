#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "rt_tasks.h"
#include "calculus.h"

// (g) Polar coordinates, eq. (9)-(11): e, psi and alpha from x_bar. Period: 10 ms.
void *gen_polar(void *data_t_polar){
    Polar *data_polar = (Polar *)data_t_polar;

    struct timespec next_activation;
    next_activation.tv_sec = data_polar->timer_init.tv_sec;
    next_activation.tv_nsec = data_polar->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_polar->timer_init);
    int64_t next_activation_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    double x_bar[3];
    double e;
    double psi;
    double alpha;

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation);
    if(ret_clk_n != 0){
        fprintf(stderr, "gen_polar: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("gen_polar: clock_gettime");
            return (void *)(intptr_t)1;
        }

//***************************Critical************************************************
        if(cs_enter(&data_polar->cs_x_bar->sem_x_bar, CEIL_X_BAR, &old_sched) == -1){
            perror("gen_polar: cs_enter cs_x_bar");
            return (void *)(intptr_t)1;
        }
        x_bar[0] = data_polar->cs_x_bar->x_bar[0];
        x_bar[1] = data_polar->cs_x_bar->x_bar[1];
        x_bar[2] = data_polar->cs_x_bar->x_bar[2];
        if(cs_exit(&data_polar->cs_x_bar->sem_x_bar, &old_sched) == -1){
            perror("gen_polar: cs_exit cs_x_bar");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        /* eq. (9), (10) and (11) */
        e = sqrt(x_bar[0] * x_bar[0] + x_bar[1] * x_bar[1]);
        psi = atan2(x_bar[1], x_bar[0]);
        alpha = wrap_angle(x_bar[2] - psi);

//***************************Critical************************************************
        // e, psi and alpha are written together, so (h) never mixes two activations
        if(cs_enter(&data_polar->cs_polar->sem_polar, CEIL_POLAR, &old_sched) == -1){
            perror("gen_polar: cs_enter cs_polar");
            return (void *)(intptr_t)1;
        }
        data_polar->cs_polar->e = e;
        data_polar->cs_polar->psi = psi;
        data_polar->cs_polar->alpha = alpha;
        if(cs_exit(&data_polar->cs_polar->sem_polar, &old_sched) == -1){
            perror("gen_polar: cs_exit cs_polar");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        if(timing_stop(&data_polar->timing, next_activation_ns, &start_mono, &start_cpu) == -1){
            perror("gen_polar: clock_gettime");
            return (void *)(intptr_t)1;
        }

        timespec_add_ns(&next_activation, T_POLAR_NS);
        next_activation_ns = timespec_to_ns(next_activation);

        ret_clk_n = sleep_until(&next_activation);
        if(ret_clk_n != 0){
            fprintf(stderr, "gen_polar: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_polar->cs_end) == -1){
        perror("gen_polar: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
