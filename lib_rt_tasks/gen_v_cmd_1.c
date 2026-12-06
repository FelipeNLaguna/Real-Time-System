#include "rt_tasks.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

void *gen_v_cmd_1(void *data_t_v_cmd_1){
    V_cmd_1 *data_v_cmd_1 = (V_cmd_1 *)data_t_v_cmd_1;

    double integrate_v_cmd_1 = 0;

    struct timespec timer_v_cmd_1;
    struct timespec next_activation_v_cmd_1;
    next_activation_v_cmd_1.tv_nsec = data_v_cmd_1->timer_init.tv_nsec;
    next_activation_v_cmd_1.tv_sec = data_v_cmd_1->timer_init.tv_sec;
    int64_t time_v_cmd_1;
    int64_t time_init;
    int ret_clk_n;
    int res_v_cmd_1 = 0;
    int ret_wait_u;
    int ret_wait_u_r;
    int ret_wait_v_cmd_1;
    double u[2];
    double u_r[2];
    double v_cmd_1;

    time_init = timespec_to_ns(data_v_cmd_1->timer_init);
    int64_t next_activation_v_cmd_1_time_ns = 0;

    while(next_activation_v_cmd_1_time_ns - time_init < DURATION_NS){
        if(clock_gettime(CLOCK_MONOTONIC, &timer_v_cmd_1) == -1){
            perror("v_cmd_1: clock_gettime");
            res_v_cmd_1 = 1;
            return (void *)(intptr_t)res_v_cmd_1;
        }
        
        time_v_cmd_1 = timespec_to_ns(timer_v_cmd_1);
        
//***************************Critical************************************************        
        while(((ret_wait_u = sem_wait(&data_v_cmd_1->cs_u->sem_variable_u)) == -1) && errno == EINTR){
           // try again after EINTR
        }
        if(ret_wait_u == -1){
            perror("v_cmd_1: sem_wait");
            res_v_cmd_1 = 1;
            return (void *)(intptr_t) res_v_cmd_1;
        }
        u[0] = data_v_cmd_1->cs_u->u_rt[0];
        if(sem_post(&data_v_cmd_1->cs_u->sem_variable_u) < 0){
            perror("v_cmd_1: sem_post");
            res_v_cmd_1 = 1;
            return (void *)(intptr_t) res_v_cmd_1;
        }
//*********************************************************************************

//***************************Critical************************************************        
        while(((ret_wait_u_r = sem_wait(&data_v_cmd_1->cs_u_r->sem_u_r)) == -1) && errno == EINTR){
           // try again after EINTR
        }
        if(ret_wait_u_r == -1){
            perror("v_cmd_1: sem_wait");
            res_v_cmd_1 = 1;
            return (void *)(intptr_t) res_v_cmd_1;
        }
        u_r[0] = data_v_cmd_1->cs_u_r->u_r[0];
        if(sem_post(&data_v_cmd_1->cs_u_r->sem_u_r) < 0){
            perror("v_cmd_1: sem_post");
            res_v_cmd_1 = 1;
            return (void *)(intptr_t) res_v_cmd_1;
        }
//*********************************************************************************

        v_cmd_1 = KP * (u_r[0] - u[0]) + KI * integrate_v_cmd_1;
        integrate_v_cmd_1 += (u_r[0] - u[0]) * T_PI_S;

//*************************Critical***************************
        while(((ret_wait_v_cmd_1 = sem_wait(&data_v_cmd_1->cs_v_cmd_1->sem_v_cmd_1)) == -1) && errno == EINTR){
            // try again after EINTR
        }
        if(ret_wait_v_cmd_1 == -1){
            perror("v_cmd_1: sem_wait");
            res_v_cmd_1 = 1;
            return (void *)(intptr_t) res_v_cmd_1;
        }
        data_v_cmd_1->cs_v_cmd_1->v_cmd_1 = v_cmd_1;
        if(sem_post(&data_v_cmd_1->cs_v_cmd_1->sem_v_cmd_1) < 0){
            perror("v_cmd_1: sem_post");
            res_v_cmd_1 = 1;
            return (void *)(intptr_t)res_v_cmd_1;
        } 
//*********************************************************************           

        
        timespec_add_ns(&next_activation_v_cmd_1, T_PI_NS);
        next_activation_v_cmd_1_time_ns = timespec_to_ns(next_activation_v_cmd_1);

        ret_clk_n = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next_activation_v_cmd_1, NULL);
        while (ret_clk_n == EINTR){
            ret_clk_n = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next_activation_v_cmd_1, NULL);
        }
        if(ret_clk_n > 0){
            fprintf(stderr, "v_cmd_1: clock_nanosleep: %s\n", strerror(ret_clk_n));
            res_v_cmd_1 = 1;
            return (void *)(intptr_t) res_v_cmd_1;
        }
    }



    int ret_wait_end;

// ***********************************Critical********************************************************
    while(((ret_wait_end = sem_wait(&data_v_cmd_1->cs_end->sem_end)) == -1) && errno == EINTR){
            // try again after EINTR
    }
    if(ret_wait_end == -1){
        perror("v_cmd_1: sem_wait sem_end");
        res_v_cmd_1 = 1;
        return (void *)(intptr_t) res_v_cmd_1;
    }

    data_v_cmd_1->cs_end->num_threads_finished = data_v_cmd_1->cs_end->num_threads_finished + 1;

    if(sem_post(&data_v_cmd_1->cs_end->sem_end) < 0){
        perror("v_cmd_1: sem_post sem_end");
        res_v_cmd_1 = 1;
        return (void *)(intptr_t) res_v_cmd_1;
    }
// ************************************************************************************************************    

    return (void *)(intptr_t)res_v_cmd_1;
}
