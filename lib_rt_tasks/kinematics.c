#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "rt_tasks.h"
#include "calculus.h"

// (b) Kinematics of the robot, eq. (1) and (3): x' = B(theta) u, y = x.
// Period: 10 ms. Sends y(k) and u(k) to the logger.
void *kinematics(void *data_t_kin){
    Kinematics *data_kin = (Kinematics *)data_t_kin;

    struct timespec next_activation;
    next_activation.tv_sec = data_kin->timer_init.tv_sec;
    next_activation.tv_nsec = data_kin->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_kin->timer_init);
    int64_t next_activation_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    // x[0] holds the position x_c
    // x[1] holds the position y_c
    // x[2] holds the orientation theta
    double x[3] = {0.0, 1.0, 0.0}; // x(0) = [0 1 0]
    double pre_x[3];
    double x_der[3];
    double u[2];
    struct log_record log_kin;

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation);
    if(ret_clk_n != 0){
        fprintf(stderr, "kinematics: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("kinematics: clock_gettime");
            return (void *)(intptr_t)1;
        }

//***************************Critical************************************************
        if(cs_enter(&data_kin->cs_u->sem_variable_u, CEIL_U, &old_sched) == -1){
            perror("kinematics: cs_enter cs_u");
            return (void *)(intptr_t)1;
        }
        u[0] = data_kin->cs_u->u_rt[0];
        u[1] = data_kin->cs_u->u_rt[1];
        if(cs_exit(&data_kin->cs_u->sem_variable_u, &old_sched) == -1){
            perror("kinematics: cs_exit cs_u");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

//***************************Critical************************************************
        // y = x, eq. (3): the output is the state itself
        if(cs_enter(&data_kin->cs_x->sem_x, CEIL_X, &old_sched) == -1){
            perror("kinematics: cs_enter cs_x");
            return (void *)(intptr_t)1;
        }
        data_kin->cs_x->x[0] = x[0];
        data_kin->cs_x->x[1] = x[1];
        data_kin->cs_x->x[2] = x[2];
        if(cs_exit(&data_kin->cs_x->sem_x, &old_sched) == -1){
            perror("kinematics: cs_exit cs_x");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        log_kin.time_us = (timespec_to_ns(start_mono) - time_init) / 1000;
        log_kin.u[0] = u[0];
        log_kin.u[1] = u[1];
        log_kin.y[0] = x[0];
        log_kin.y[1] = x[1];
        log_kin.y[2] = x[2];
        log_kin.process_name = TASK_KIN;

//***************************Critical: log queue**************************************
        // The queue holds the whole run (see buffer.h), so can_send never blocks
        if(sem_wait_retry(&data_kin->cs_buffer->can_send) == -1){
            perror("kinematics: sem_wait can_send");
            return (void *)(intptr_t)1;
        }
        if(cs_enter(&data_kin->cs_buffer->sem_buffer, CEIL_BUFFER, &old_sched) == -1){
            perror("kinematics: cs_enter sem_buffer");
            return (void *)(intptr_t)1;
        }
        if(buffer_append(&log_kin, &data_kin->cs_buffer->buf) < 0){
            fprintf(stderr, "kinematics: buffer_append\n");
            cs_exit(&data_kin->cs_buffer->sem_buffer, &old_sched);
            return (void *)(intptr_t)1;
        }
        if(cs_exit(&data_kin->cs_buffer->sem_buffer, &old_sched) == -1){
            perror("kinematics: cs_exit sem_buffer");
            return (void *)(intptr_t)1;
        }
        if(sem_post(&data_kin->cs_buffer->can_save) < 0){
            perror("kinematics: sem_post can_save");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        /* x(k+1) = x(k) + T * x'(k), Euler with dt = 0.01 s */
        derivate(u, x, x_der);
        for(int i = 0; i < 3; i++){
            pre_x[i] = x[i];
        }
        next_x(x, pre_x, x_der, T_KIN_S);

        if(timing_stop(&data_kin->timing, next_activation_ns, &start_mono, &start_cpu) == -1){
            perror("kinematics: clock_gettime");
            return (void *)(intptr_t)1;
        }

        timespec_add_ns(&next_activation, T_KIN_NS);
        next_activation_ns = timespec_to_ns(next_activation);

        ret_clk_n = sleep_until(&next_activation);
        if(ret_clk_n != 0){
            fprintf(stderr, "kinematics: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_kin->cs_end) == -1){
        perror("kinematics: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
