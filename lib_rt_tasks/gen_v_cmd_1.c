#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "rt_tasks.h"

// (d) PI controller of the linear velocity, eq. (6): v1 = Kp e1 + Ki integral(e1).
// Period: 2 ms.
void *gen_v_cmd_1(void *data_t_v_cmd_1){
    V_cmd_1 *data_v_cmd_1 = (V_cmd_1 *)data_t_v_cmd_1;

    struct timespec next_activation_v_cmd_1;
    next_activation_v_cmd_1.tv_sec = data_v_cmd_1->timer_init.tv_sec;
    next_activation_v_cmd_1.tv_nsec = data_v_cmd_1->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_v_cmd_1->timer_init);
    int64_t next_activation_v_cmd_1_time_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;

    double integrate_v_cmd_1 = 0; // I(k): kept between activations
    double u_1;
    double u_r_1;
    double e_1;
    double v_cmd_1;

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation_v_cmd_1);
    if(ret_clk_n != 0){
        fprintf(stderr, "gen_v_cmd_1: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_v_cmd_1_time_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("gen_v_cmd_1: clock_gettime");
            return (void *)(intptr_t)1;
        }

//***************************Critical************************************************
        if(sem_wait_retry(&data_v_cmd_1->cs_u->sem_variable_u) == -1){
            perror("gen_v_cmd_1: sem_wait cs_u");
            return (void *)(intptr_t)1;
        }
        u_1 = data_v_cmd_1->cs_u->u_rt[0];
        if(sem_post(&data_v_cmd_1->cs_u->sem_variable_u) < 0){
            perror("gen_v_cmd_1: sem_post cs_u");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

//***************************Critical************************************************
        if(sem_wait_retry(&data_v_cmd_1->cs_u_r->sem_u_r) == -1){
            perror("gen_v_cmd_1: sem_wait cs_u_r");
            return (void *)(intptr_t)1;
        }
        u_r_1 = data_v_cmd_1->cs_u_r->u_r[0];
        if(sem_post(&data_v_cmd_1->cs_u_r->sem_u_r) < 0){
            perror("gen_v_cmd_1: sem_post cs_u_r");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        /* I(k) = I(k-1) + e*T is updated after v: v uses I(k-1) (forward Euler) */
        e_1 = u_r_1 - u_1;
        v_cmd_1 = KP * e_1 + KI * integrate_v_cmd_1;
        integrate_v_cmd_1 += e_1 * T_PI_S;

//***************************Critical************************************************
        if(sem_wait_retry(&data_v_cmd_1->cs_v_cmd_1->sem_v_cmd_1) == -1){
            perror("gen_v_cmd_1: sem_wait cs_v_cmd_1");
            return (void *)(intptr_t)1;
        }
        data_v_cmd_1->cs_v_cmd_1->v_cmd_1 = v_cmd_1;
        if(sem_post(&data_v_cmd_1->cs_v_cmd_1->sem_v_cmd_1) < 0){
            perror("gen_v_cmd_1: sem_post cs_v_cmd_1");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        if(timing_stop(&data_v_cmd_1->timing, next_activation_v_cmd_1_time_ns, &start_mono, &start_cpu) == -1){
            perror("gen_v_cmd_1: clock_gettime");
            return (void *)(intptr_t)1;
        }

        timespec_add_ns(&next_activation_v_cmd_1, T_PI_NS);
        next_activation_v_cmd_1_time_ns = timespec_to_ns(next_activation_v_cmd_1);

        ret_clk_n = sleep_until(&next_activation_v_cmd_1);
        if(ret_clk_n != 0){
            fprintf(stderr, "gen_v_cmd_1: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_v_cmd_1->cs_end) == -1){
        perror("gen_v_cmd_1: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
