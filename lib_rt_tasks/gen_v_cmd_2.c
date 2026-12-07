#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "rt_tasks.h"

// (e) PI controller of the angular velocity, eq. (6): v2 = Kp e2 + Ki integral(e2).
// Period: 2 ms.
void *gen_v_cmd_2(void *data_t_v_cmd_2){
    V_cmd_2 *data_v_cmd_2 = (V_cmd_2 *)data_t_v_cmd_2;

    struct timespec next_activation_v_cmd_2;
    next_activation_v_cmd_2.tv_sec = data_v_cmd_2->timer_init.tv_sec;
    next_activation_v_cmd_2.tv_nsec = data_v_cmd_2->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_v_cmd_2->timer_init);
    int64_t next_activation_v_cmd_2_time_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    double integrate_v_cmd_2 = 0; // I(k): kept between activations
    double u_2;
    double u_r_2;
    double e_2;
    double v_cmd_2;

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation_v_cmd_2);
    if(ret_clk_n != 0){
        fprintf(stderr, "gen_v_cmd_2: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_v_cmd_2_time_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("gen_v_cmd_2: clock_gettime");
            return (void *)(intptr_t)1;
        }

//***************************Critical************************************************
        if(cs_enter(&data_v_cmd_2->cs_u->sem_variable_u, CEIL_U, &old_sched) == -1){
            perror("gen_v_cmd_2: cs_enter cs_u");
            return (void *)(intptr_t)1;
        }
        u_2 = data_v_cmd_2->cs_u->u_rt[1];
        if(cs_exit(&data_v_cmd_2->cs_u->sem_variable_u, &old_sched) == -1){
            perror("gen_v_cmd_2: cs_exit cs_u");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

//***************************Critical************************************************
        if(cs_enter(&data_v_cmd_2->cs_u_r->sem_u_r, CEIL_U_R, &old_sched) == -1){
            perror("gen_v_cmd_2: cs_enter cs_u_r");
            return (void *)(intptr_t)1;
        }
        u_r_2 = data_v_cmd_2->cs_u_r->u_r[1];
        if(cs_exit(&data_v_cmd_2->cs_u_r->sem_u_r, &old_sched) == -1){
            perror("gen_v_cmd_2: cs_exit cs_u_r");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        /* I(k) = I(k-1) + e*T is updated after v: v uses I(k-1) (forward Euler) */
        e_2 = u_r_2 - u_2;
        v_cmd_2 = KP * e_2 + KI * integrate_v_cmd_2;
        integrate_v_cmd_2 += e_2 * T_PI_S;

//***************************Critical************************************************
        if(cs_enter(&data_v_cmd_2->cs_v_cmd_2->sem_v_cmd_2, CEIL_V_CMD_2, &old_sched) == -1){
            perror("gen_v_cmd_2: cs_enter cs_v_cmd_2");
            return (void *)(intptr_t)1;
        }
        data_v_cmd_2->cs_v_cmd_2->v_cmd_2 = v_cmd_2;
        if(cs_exit(&data_v_cmd_2->cs_v_cmd_2->sem_v_cmd_2, &old_sched) == -1){
            perror("gen_v_cmd_2: cs_exit cs_v_cmd_2");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        if(timing_stop(&data_v_cmd_2->timing, next_activation_v_cmd_2_time_ns, &start_mono, &start_cpu) == -1){
            perror("gen_v_cmd_2: clock_gettime");
            return (void *)(intptr_t)1;
        }

        timespec_add_ns(&next_activation_v_cmd_2, T_PI_NS);
        next_activation_v_cmd_2_time_ns = timespec_to_ns(next_activation_v_cmd_2);

        ret_clk_n = sleep_until(&next_activation_v_cmd_2);
        if(ret_clk_n != 0){
            fprintf(stderr, "gen_v_cmd_2: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_v_cmd_2->cs_end) == -1){
        perror("gen_v_cmd_2: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
