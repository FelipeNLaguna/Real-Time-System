#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "rt_tasks.h"
#include "calculus.h"

// (c) Feedback linearization, eq. (4): tau = F^-1 (v - f(u)). Period: 1 ms.
void *gen_torque(void *data_t_torque){
    Torque *data_torque = (Torque *)data_t_torque;

    // F is constant, so F^-1 is computed only once, before the loop
    double f_inv[2][2];
    if(inv_matrix(f_inv, F_MAT) != 0){
        fprintf(stderr, "gen_torque: F matrix is singular\n");
        return (void *)(intptr_t)1;
    }

    struct timespec next_activation;
    next_activation.tv_sec = data_torque->timer_init.tv_sec;
    next_activation.tv_nsec = data_torque->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_torque->timer_init);
    int64_t next_activation_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    double u[2];
    double v[2];
    double f_val[2];
    double diff[2];
    double tau[2];

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation);
    if(ret_clk_n != 0){
        fprintf(stderr, "gen_torque: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("gen_torque: clock_gettime");
            return (void *)(intptr_t)1;
        }

//***************************Critical************************************************
        if(cs_enter(&data_torque->cs_u->sem_variable_u, CEIL_U, &old_sched) == -1){
            perror("gen_torque: cs_enter cs_u");
            return (void *)(intptr_t)1;
        }
        u[0] = data_torque->cs_u->u_rt[0];
        u[1] = data_torque->cs_u->u_rt[1];
        if(cs_exit(&data_torque->cs_u->sem_variable_u, &old_sched) == -1){
            perror("gen_torque: cs_exit cs_u");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

//***************************Critical************************************************
        if(cs_enter(&data_torque->cs_v_cmd_1->sem_v_cmd_1, CEIL_V_CMD_1, &old_sched) == -1){
            perror("gen_torque: cs_enter cs_v_cmd_1");
            return (void *)(intptr_t)1;
        }
        v[0] = data_torque->cs_v_cmd_1->v_cmd_1;
        if(cs_exit(&data_torque->cs_v_cmd_1->sem_v_cmd_1, &old_sched) == -1){
            perror("gen_torque: cs_exit cs_v_cmd_1");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

//***************************Critical************************************************
        if(cs_enter(&data_torque->cs_v_cmd_2->sem_v_cmd_2, CEIL_V_CMD_2, &old_sched) == -1){
            perror("gen_torque: cs_enter cs_v_cmd_2");
            return (void *)(intptr_t)1;
        }
        v[1] = data_torque->cs_v_cmd_2->v_cmd_2;
        if(cs_exit(&data_torque->cs_v_cmd_2->sem_v_cmd_2, &old_sched) == -1){
            perror("gen_torque: cs_exit cs_v_cmd_2");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        /* tau = F^-1 * (v - f(u)) */
        f_u(u, f_val);
        diff[0] = v[0] - f_val[0];
        diff[1] = v[1] - f_val[1];
        tau[0] = f_inv[0][0] * diff[0] + f_inv[0][1] * diff[1];
        tau[1] = f_inv[1][0] * diff[0] + f_inv[1][1] * diff[1];

//***************************Critical************************************************
        if(cs_enter(&data_torque->cs_torque->sem_torque, CEIL_TORQUE, &old_sched) == -1){
            perror("gen_torque: cs_enter cs_torque");
            return (void *)(intptr_t)1;
        }
        data_torque->cs_torque->torque[0] = tau[0];
        data_torque->cs_torque->torque[1] = tau[1];
        if(cs_exit(&data_torque->cs_torque->sem_torque, &old_sched) == -1){
            perror("gen_torque: cs_exit cs_torque");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        if(timing_stop(&data_torque->timing, next_activation_ns, &start_mono, &start_cpu) == -1){
            perror("gen_torque: clock_gettime");
            return (void *)(intptr_t)1;
        }

        timespec_add_ns(&next_activation, T_TORQUE_NS);
        next_activation_ns = timespec_to_ns(next_activation);

        ret_clk_n = sleep_until(&next_activation);
        if(ret_clk_n != 0){
            fprintf(stderr, "gen_torque: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_torque->cs_end) == -1){
        perror("gen_torque: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
