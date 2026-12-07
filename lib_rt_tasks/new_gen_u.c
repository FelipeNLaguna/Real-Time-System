#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "rt_tasks.h"
#include "calculus.h"

// (a) Dynamics of the robot, eq. (2): u' = f(u) + F * tau. Period: 1 ms.
void *new_gen_u(void *data_t_u){
    Gen_u *data_u = (Gen_u *)data_t_u;

    struct timespec next_activation;
    next_activation.tv_sec = data_u->timer_init.tv_sec;
    next_activation.tv_nsec = data_u->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_u->timer_init);
    int64_t next_activation_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    double u[2] = {0.0, 0.0}; // state of the task: it is kept between activations
    double tau[2];
    double f_val[2];
    double u_dot[2];

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation);
    if(ret_clk_n != 0){
        fprintf(stderr, "new_gen_u: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("new_gen_u: clock_gettime");
            return (void *)(intptr_t)1;
        }

//***************************Critical************************************************
        if(cs_enter(&data_u->cs_torque->sem_torque, CEIL_TORQUE, &old_sched) == -1){
            perror("new_gen_u: cs_enter cs_torque");
            return (void *)(intptr_t)1;
        }
        tau[0] = data_u->cs_torque->torque[0];
        tau[1] = data_u->cs_torque->torque[1];
        if(cs_exit(&data_u->cs_torque->sem_torque, &old_sched) == -1){
            perror("new_gen_u: cs_exit cs_torque");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        /* u_dot = f(u) + F * tau, integrated with Euler (dt = 0.001 s) */
        f_u(u, f_val);
        for(int i = 0; i < 2; i++){
            u_dot[i] = f_val[i] + F_MAT[i][0] * tau[0] + F_MAT[i][1] * tau[1];
            u[i] += u_dot[i] * T_DYN_S;
        }

//***************************Critical************************************************
        if(cs_enter(&data_u->cs_u->sem_variable_u, CEIL_U, &old_sched) == -1){
            perror("new_gen_u: cs_enter cs_u");
            return (void *)(intptr_t)1;
        }
        data_u->cs_u->u_rt[0] = u[0];
        data_u->cs_u->u_rt[1] = u[1];
        if(cs_exit(&data_u->cs_u->sem_variable_u, &old_sched) == -1){
            perror("new_gen_u: cs_exit cs_u");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        if(timing_stop(&data_u->timing, next_activation_ns, &start_mono, &start_cpu) == -1){
            perror("new_gen_u: clock_gettime");
            return (void *)(intptr_t)1;
        }

        timespec_add_ns(&next_activation, T_DYN_NS);
        next_activation_ns = timespec_to_ns(next_activation);

        ret_clk_n = sleep_until(&next_activation);
        if(ret_clk_n != 0){
            fprintf(stderr, "new_gen_u: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_u->cs_end) == -1){
        perror("new_gen_u: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
