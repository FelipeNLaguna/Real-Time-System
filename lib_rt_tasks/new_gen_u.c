#include "rt_tasks.h"
#include "calculus.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define LOG_SAMPLES 200

void *new_gen_u(void *data_t_u){
    Gen_u *data_u = (Gen_u *)data_t_u;

    struct timespec next_activation;
    next_activation.tv_sec = data_u->timer_init.tv_sec;
    next_activation.tv_nsec = data_u->timer_init.tv_nsec;

    int64_t time_init = timespec_to_ns(data_u->timer_init);
    int64_t next_activation_ns = time_init;

    double u[2] = {0.0, 0.0};
    double tau[2];
    double f_val[2];
    double u_dot[2];

    double u_log[LOG_SAMPLES][2];
    int log_idx = 0;

    int ret_wait;
    int ret_clk_n;

    while(next_activation_ns - time_init < DURATION_NS){

        /* Read torque */
        while(((ret_wait = sem_wait(&data_u->cs_torque->sem_torque)) == -1) && errno == EINTR){
            // try again after EINTR
        }
        if(ret_wait == -1){
            perror("new_gen_u: sem_wait cs_torque");
            return (void *)(intptr_t)1;
        }
        tau[0] = data_u->cs_torque->torque[0];
        tau[1] = data_u->cs_torque->torque[1];
        if(sem_post(&data_u->cs_torque->sem_torque) < 0){
            perror("new_gen_u: sem_post cs_torque");
            return (void *)(intptr_t)1;
        }

        /* Compute u_dot = f(u) + F * tau and integrate with Euler (dt = 0.001 s) */
        f_u(u, f_val);
        for(int i = 0; i < 2; i++){
            u_dot[i] = f_val[i] + F_MAT[i][0] * tau[0] + F_MAT[i][1] * tau[1];
            u[i] += u_dot[i] * T_DYN_S;
        }

        /* Write u */
        while(((ret_wait = sem_wait(&data_u->cs_u->sem_variable_u)) == -1) && errno == EINTR){
            // try again after EINTR
        }
        if(ret_wait == -1){
            perror("new_gen_u: sem_wait cs_u");
            return (void *)(intptr_t)1;
        }
        data_u->cs_u->u_rt[0] = u[0];
        data_u->cs_u->u_rt[1] = u[1];
        if(sem_post(&data_u->cs_u->sem_variable_u) < 0){
            perror("new_gen_u: sem_post cs_u");
            return (void *)(intptr_t)1;
        }

        /* Store the first 200 activations in memory */
        if(log_idx < LOG_SAMPLES){
            u_log[log_idx][0] = u[0];
            u_log[log_idx][1] = u[1];
            log_idx++;
        }

        timespec_add_ns(&next_activation, T_DYN_NS);
        next_activation_ns = timespec_to_ns(next_activation);

        ret_clk_n = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next_activation, NULL);
        while(ret_clk_n == EINTR){
            ret_clk_n = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next_activation, NULL);
        }
        if(ret_clk_n > 0){
            fprintf(stderr, "new_gen_u: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    while(((ret_wait = sem_wait(&data_u->cs_end->sem_end)) == -1) && errno == EINTR){
        // try again after EINTR
    }
    if(ret_wait == -1){
        perror("new_gen_u: sem_wait cs_end");
        return (void *)(intptr_t)1;
    }
    data_u->cs_end->num_threads_finished++;
    if(sem_post(&data_u->cs_end->sem_end) < 0){
        perror("new_gen_u: sem_post cs_end");
        return (void *)(intptr_t)1;
    }

    /* Print CSV only after the RT loop finishes */
    printf("t_ms,u1,u2\n");
    for(int i = 0; i < log_idx; i++){
        printf("%d,%.6f,%.6f\n", i, u_log[i][0], u_log[i][1]);
    }

    return (void *)(intptr_t)0;
}