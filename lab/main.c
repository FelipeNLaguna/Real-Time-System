#define _USE_MATH_DEFINES
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include <sched.h>
#include <signal.h>
#include <pthread.h>
#include "rt_tasks.h"

#define PRIO_NEW_GEN_U  90
#define PRIO_GEN_TORQUE 80
#define PRIO_V_CMD      70

int create_threads(pthread_t *thread, void *(*start_routine)(void *), void *arg, int policy, int priority){
    pthread_attr_t attr;
    struct sched_param param;
    int ret;

    pthread_attr_init(&attr);

    ret = pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    if(ret != 0){
        fprintf(stderr, "main: setinheritsched: %s\n", strerror(ret));
        return ret;
    }

    ret = pthread_attr_setschedpolicy(&attr, policy);
    if(ret != 0){
        fprintf(stderr, "main: setschedpolicy: %s\n", strerror(ret));
        return ret;
    }

    param.sched_priority = priority;
    ret = pthread_attr_setschedparam(&attr, &param);
    if(ret != 0){
        fprintf(stderr, "main: setscheparam: %s\n", strerror(ret));
        return ret;
    }

    ret = pthread_create(thread, &attr, start_routine, arg);
    pthread_attr_destroy(&attr);
    
    if(ret != 0){
        fprintf(stderr, "main: pthread_create: %s\n", strerror(ret));
    }
    return ret;
}

int main(void){

    if(mlockall(MCL_CURRENT | MCL_FUTURE) == -1){
        perror("main: mlockall");
        return 1;
    }

    struct critical_u cs_u;
    struct critical_torque cs_torque;
    struct critical_v_cmd_1 cs_v_cmd_1;
    struct critical_v_cmd_2 cs_v_cmd_2;
    struct critical_u_r cs_u_r;
    struct critical_end cs_end;

    if(sem_init(&cs_u.sem_variable_u, 0, 1) == -1){
        perror("main: sem_init cs_u");
        return 1;
    }
    if(sem_init(&cs_torque.sem_torque, 0, 1) == -1){
        perror("main: sem_init cs_torque");
        return 1;
    }
    if(sem_init(&cs_v_cmd_1.sem_v_cmd_1, 0, 1) == -1){
        perror("main: sem_init cs_v_cmd_1");
        return 1;
    }
    if(sem_init(&cs_v_cmd_2.sem_v_cmd_2, 0, 1) == -1){
        perror("main: sem_init cs_v_cmd_2");
        return 1;
    }
    if(sem_init(&cs_u_r.sem_u_r, 0, 1) == -1){
        perror("main: sem_init cs_u_r");
        return 1;
    }
    if(sem_init(&cs_end.sem_end, 0, 1) == -1){
        perror("main: sem_init cs_end");
        return 1;
    }

    cs_u.u_rt[0] = 0.0;
    cs_u.u_rt[1] = 0.0;
    cs_torque.torque[0] = 0.0;
    cs_torque.torque[1] = 0.0;
    cs_v_cmd_1.v_cmd_1 = 0.0;
    cs_v_cmd_2.v_cmd_2 = 0.0;
    cs_u_r.u_r[0] = 1.0;
    cs_u_r.u_r[1] = 0.0;
    cs_end.num_threads_finished = 0;

    struct timespec timer_init;
    if(clock_gettime(CLOCK_MONOTONIC, &timer_init) == -1){
        perror("main: clock_gettime");
        return 1;
    }

    Gen_u data_gen_u = {0};
    data_gen_u.cs_u = &cs_u;
    data_gen_u.cs_torque = &cs_torque;
    data_gen_u.timer_init = timer_init;
    data_gen_u.cs_end = &cs_end;

    Torque data_torque = {0};
    data_torque.cs_torque = &cs_torque;
    data_torque.cs_u = &cs_u;
    data_torque.cs_v_cmd_1 = &cs_v_cmd_1;
    data_torque.cs_v_cmd_2 = &cs_v_cmd_2;
    data_torque.timer_init = timer_init;
    data_torque.cs_end = &cs_end;

    V_cmd_1 data_v_cmd_1 = {0};
    data_v_cmd_1.cs_u = &cs_u;
    data_v_cmd_1.cs_u_r = &cs_u_r;
    data_v_cmd_1.cs_v_cmd_1 = &cs_v_cmd_1;
    data_v_cmd_1.timer_init = timer_init;
    data_v_cmd_1.cs_end = &cs_end;

    V_cmd_2 data_v_cmd_2 = {0};
    data_v_cmd_2.cs_u = &cs_u;
    data_v_cmd_2.cs_u_r = &cs_u_r;
    data_v_cmd_2.cs_v_cmd_2 = &cs_v_cmd_2;
    data_v_cmd_2.timer_init = timer_init;
    data_v_cmd_2.cs_end = &cs_end;

    pthread_t t_new_gen_u;
    pthread_t t_gen_torque;
    pthread_t t_v_cmd_1;
    pthread_t t_v_cmd_2;

    if(create_threads(&t_new_gen_u, new_gen_u, &data_gen_u, SCHED_FIFO, PRIO_NEW_GEN_U) != 0){
        return 1;
    }
    if(create_threads(&t_gen_torque, gen_torque, &data_torque, SCHED_FIFO, PRIO_GEN_TORQUE) != 0){
        return 1;
    }
    if(create_threads(&t_v_cmd_1, gen_v_cmd_1, &data_v_cmd_1, SCHED_FIFO, PRIO_V_CMD) != 0){
        return 1;
    }
    if(create_threads(&t_v_cmd_2, gen_v_cmd_2, &data_v_cmd_2, SCHED_FIFO, PRIO_V_CMD) != 0){
        return 1;
    }

    void *return_new_gen_u;
    void *return_gen_torque;
    void *return_v_cmd_1;
    void *return_v_cmd_2;

    pthread_join(t_new_gen_u, &return_new_gen_u);
    pthread_join(t_gen_torque, &return_gen_torque);
    pthread_join(t_v_cmd_1, &return_v_cmd_1);
    pthread_join(t_v_cmd_2, &return_v_cmd_2);

    int result_new_gen_u = (int)(intptr_t)return_new_gen_u;
    int result_gen_torque = (int)(intptr_t)return_gen_torque;
    int result_v_cmd_1 = (int)(intptr_t)return_v_cmd_1;
    int result_v_cmd_2 = (int)(intptr_t)return_v_cmd_2;

    if(result_new_gen_u != 0){
        fprintf(stderr, "new_gen_u return error %d\n", result_new_gen_u);
        return 1;
    }
    if(result_gen_torque != 0){
        fprintf(stderr, "gen_torque return error %d\n", result_gen_torque);
        return 1;
    }
    if(result_v_cmd_1 != 0){
        fprintf(stderr, "gen_v_cmd_1 return error %d\n", result_v_cmd_1);
        return 1;
    }
    if(result_v_cmd_2 != 0){
        fprintf(stderr, "gen_v_cmd_2 return error %d\n", result_v_cmd_2);
        return 1;
    }

    sem_destroy(&cs_u.sem_variable_u);
    sem_destroy(&cs_torque.sem_torque);
    sem_destroy(&cs_v_cmd_1.sem_v_cmd_1);
    sem_destroy(&cs_v_cmd_2.sem_v_cmd_2);
    sem_destroy(&cs_u_r.sem_u_r);
    sem_destroy(&cs_end.sem_end);

    return 0;
}