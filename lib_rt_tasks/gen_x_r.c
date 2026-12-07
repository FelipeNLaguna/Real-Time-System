#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "rt_tasks.h"

#define REF_RADIUS (5.0 / M_PI) // radius of the circles: one turn takes 10 s at 1 m/s
#define REF_OMEGA (0.2 * M_PI)  // rad/s

// (i) Reference x_r = [x_r y_r theta_r]: a circle of radius 5/pi, counterclockwise
// until t = 10 s and then clockwise on the same circle. Period: 50 ms.
// Sends x_r to the logger.
void *gen_x_r(void *data_t_x_r){
    X_r *data_x_r = (X_r *)data_t_x_r;

    struct timespec next_activation;
    next_activation.tv_sec = data_x_r->timer_init.tv_sec;
    next_activation.tv_nsec = data_x_r->timer_init.tv_nsec;
    int64_t time_init = timespec_to_ns(data_x_r->timer_init);
    int64_t next_activation_ns = time_init;
    struct timespec start_mono;
    struct timespec start_cpu;
    int ret_clk_n;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    int64_t k = 0;  // activation number: t = k * T (nominal time of the release)
    double t;
    double x_r[3];
    struct log_record log_x_r;

    /* Wait for synchronous release at t0 */
    ret_clk_n = sleep_until(&next_activation);
    if(ret_clk_n != 0){
        fprintf(stderr, "gen_x_r: initial clock_nanosleep: %s\n", strerror(ret_clk_n));
        return (void *)(intptr_t)1;
    }

    while((next_activation_ns - time_init) < DURATION_NS){
        if(timing_start(&start_mono, &start_cpu) == -1){
            perror("gen_x_r: clock_gettime");
            return (void *)(intptr_t)1;
        }

        t = k * T_X_R_S;
        x_r[0] = REF_RADIUS * cos(REF_OMEGA * t);
        if((next_activation_ns - time_init) < CHANGE_REF_NS){
            x_r[1] = REF_RADIUS * sin(REF_OMEGA * t);
            x_r[2] = REF_OMEGA * t;
        }
        else{
            x_r[1] = -REF_RADIUS * sin(REF_OMEGA * t);
            x_r[2] = -REF_OMEGA * t;
        }

//***************************Critical************************************************
        if(cs_enter(&data_x_r->cs_x_r->sem_x_r, CEIL_X_R, &old_sched) == -1){
            perror("gen_x_r: cs_enter cs_x_r");
            return (void *)(intptr_t)1;
        }
        data_x_r->cs_x_r->x_r[0] = x_r[0];
        data_x_r->cs_x_r->x_r[1] = x_r[1];
        data_x_r->cs_x_r->x_r[2] = x_r[2];
        if(cs_exit(&data_x_r->cs_x_r->sem_x_r, &old_sched) == -1){
            perror("gen_x_r: cs_exit cs_x_r");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        log_x_r.time_us = (timespec_to_ns(start_mono) - time_init) / 1000;
        log_x_r.u[0] = 0.0;
        log_x_r.u[1] = 0.0;
        log_x_r.y[0] = x_r[0];
        log_x_r.y[1] = x_r[1];
        log_x_r.y[2] = x_r[2];
        log_x_r.process_name = TASK_X_R;

//***************************Critical: log queue**************************************
        if(sem_wait_retry(&data_x_r->cs_buffer->can_send) == -1){
            perror("gen_x_r: sem_wait can_send");
            return (void *)(intptr_t)1;
        }
        if(cs_enter(&data_x_r->cs_buffer->sem_buffer, CEIL_BUFFER, &old_sched) == -1){
            perror("gen_x_r: cs_enter sem_buffer");
            return (void *)(intptr_t)1;
        }
        if(buffer_append(&log_x_r, &data_x_r->cs_buffer->buf) < 0){
            fprintf(stderr, "gen_x_r: buffer_append\n");
            cs_exit(&data_x_r->cs_buffer->sem_buffer, &old_sched);
            return (void *)(intptr_t)1;
        }
        if(cs_exit(&data_x_r->cs_buffer->sem_buffer, &old_sched) == -1){
            perror("gen_x_r: cs_exit sem_buffer");
            return (void *)(intptr_t)1;
        }
        if(sem_post(&data_x_r->cs_buffer->can_save) < 0){
            perror("gen_x_r: sem_post can_save");
            return (void *)(intptr_t)1;
        }
//*********************************************************************************

        if(timing_stop(&data_x_r->timing, next_activation_ns, &start_mono, &start_cpu) == -1){
            perror("gen_x_r: clock_gettime");
            return (void *)(intptr_t)1;
        }

        k++;
        timespec_add_ns(&next_activation, T_X_R_NS);
        next_activation_ns = timespec_to_ns(next_activation);

        ret_clk_n = sleep_until(&next_activation);
        if(ret_clk_n != 0){
            fprintf(stderr, "gen_x_r: clock_nanosleep: %s\n", strerror(ret_clk_n));
            return (void *)(intptr_t)1;
        }
    }

    if(finish_task(data_x_r->cs_end) == -1){
        perror("gen_x_r: sem_end");
        return (void *)(intptr_t)1;
    }
    return (void *)(intptr_t)0;
}
