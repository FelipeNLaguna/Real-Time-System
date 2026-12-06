#include "rt_tasks.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

void *gen_v_cmd_2(void *data_t_v_cmd_2){
    V_cmd_2 *data_v_cmd_2 = (V_cmd_2 *)data_t_v_cmd_2;

    double integrate_v_cmd_2 = 0;

    struct timespec timer_v_cmd_2;
    struct timespec next_activation_v_cmd_2;
    next_activation_v_cmd_2.tv_nsec = data_v_cmd_2->timer_init.tv_nsec;
    next_activation_v_cmd_2.tv_sec = data_v_cmd_2->timer_init.tv_sec;
    int64_t time_v_cmd_2;
    int64_t time_init;
    int ret_clk_n;
    int res_v_cmd_2 = 0;
    int ret_wait_u;
    int ret_wait_u_r;
    int ret_wait_v_cmd_2;
    double u[2];
    double u_r[2];
    double v_cmd_2;

    time_init = timespec_to_ns(data_v_cmd_2->timer_init);
    int64_t next_activation_v_cmd_2_time_ns = 0;

    while(next_activation_v_cmd_2_time_ns - time_init < DURATION_NS){
        if(clock_gettime(CLOCK_MONOTONIC, &timer_v_cmd_2) == -1){
            perror("v_cmd_2: clock_gettime");
            res_v_cmd_2 = 1;
            return (void *)(intptr_t)res_v_cmd_2;
        }
        
        time_v_cmd_2 = timespec_to_ns(timer_v_cmd_2);
        
//***************************Critical************************************************        
        while(((ret_wait_u = sem_wait(&data_v_cmd_2->cs_u->sem_variable_u)) == -1) && errno == EINTR){
           // try again after EINTR
        }
        if(ret_wait_u == -1){
            perror("v_cmd_2: sem_wait");
            res_v_cmd_2 = 1;
            return (void *)(intptr_t) res_v_cmd_2;
        }
        u[1] = data_v_cmd_2->cs_u->u_rt[1];
        if(sem_post(&data_v_cmd_2->cs_u->sem_variable_u) < 0){
            perror("v_cmd_2: sem_post");
            res_v_cmd_2 = 1;
            return (void *)(intptr_t) res_v_cmd_2;
        }
//*********************************************************************************

//***************************Critical************************************************        
        while(((ret_wait_u_r = sem_wait(&data_v_cmd_2->cs_u_r->sem_u_r)) == -1) && errno == EINTR){
           // try again after EINTR
        }
        if(ret_wait_u_r == -1){
            perror("v_cmd_2: sem_wait");
            res_v_cmd_2 = 1;
            return (void *)(intptr_t) res_v_cmd_2;
        }
        u_r[1] = data_v_cmd_2->cs_u_r->u_r[1];
        if(sem_post(&data_v_cmd_2->cs_u_r->sem_u_r) < 0){
            perror("v_cmd_2: sem_post");
            res_v_cmd_2 = 1;
            return (void *)(intptr_t) res_v_cmd_2;
        }
//*********************************************************************************

        v_cmd_2 = KP * (u_r[1] - u[1]) + KI * integrate_v_cmd_2;
        integrate_v_cmd_2 += (u_r[1] - u[1]) * T_PI_S;

//*************************Critical***************************
        while(((ret_wait_v_cmd_2 = sem_wait(&data_v_cmd_2->cs_v_cmd_2->sem_v_cmd_2)) == -1) && errno == EINTR){
            // try again after EINTR
        }
        if(ret_wait_v_cmd_2 == -1){
            perror("v_cmd_2: sem_wait");
            res_v_cmd_2 = 1;
            return (void *)(intptr_t) res_v_cmd_2;
        }
        data_v_cmd_2->cs_v_cmd_2->v_cmd_2 = v_cmd_2;
        if(sem_post(&data_v_cmd_2->cs_v_cmd_2->sem_v_cmd_2) < 0){
            perror("v_cmd_2: sem_post");
            res_v_cmd_2 = 1;
            return (void *)(intptr_t)res_v_cmd_2;
        } 
//*********************************************************************           

        
        timespec_add_ns(&next_activation_v_cmd_2, T_PI_NS);
        next_activation_v_cmd_2_time_ns = timespec_to_ns(next_activation_v_cmd_2);

        ret_clk_n = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next_activation_v_cmd_2, NULL);
        while (ret_clk_n == EINTR){
            ret_clk_n = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next_activation_v_cmd_2, NULL);
        }
        if(ret_clk_n > 0){
            fprintf(stderr, "v_cmd_2: clock_nanosleep: %s\n", strerror(ret_clk_n));
            res_v_cmd_2 = 1;
            return (void *)(intptr_t) res_v_cmd_2;
        }
    }



    int ret_wait_end;

// ***********************************Critical********************************************************
    while(((ret_wait_end = sem_wait(&data_v_cmd_2->cs_end->sem_end)) == -1) && errno == EINTR){
            // try again after EINTR
    }
    if(ret_wait_end == -1){
        perror("v_cmd_2: sem_wait sem_end");
        res_v_cmd_2 = 1;
        return (void *)(intptr_t) res_v_cmd_2;
    }

    data_v_cmd_2->cs_end->num_threads_finished = data_v_cmd_2->cs_end->num_threads_finished + 1;

    if(sem_post(&data_v_cmd_2->cs_end->sem_end) < 0){
        perror("v_cmd_2: sem_post sem_end");
        res_v_cmd_2 = 1;
        return (void *)(intptr_t) res_v_cmd_2;
    }
// ************************************************************************************************************    

    return (void *)(intptr_t)res_v_cmd_2;
}
