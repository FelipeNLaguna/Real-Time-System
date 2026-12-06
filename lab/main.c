#define _USE_MATH_DEFINES
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include <sched.h>
#include <pthread.h>
#include <inttypes.h>
#include <errno.h>
#include "rt_tasks.h"

#define THREAD_STACK_SIZE (256 * 1024) // 256 KiB instead of the default 8 MiB
#define NUM_TASKS_TIMING NUM_RT_TASKS

int create_threads(pthread_t *thread, void *(*start_routine)(void *), void *arg, int policy, int priority){
    pthread_attr_t attr;
    struct sched_param param;
    int ret;

    pthread_attr_init(&attr);

    ret = pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    if(ret != 0){
        fprintf(stderr, "main: setinheritsched: %s\n", strerror(ret));
        pthread_attr_destroy(&attr);
        return ret;
    }

    ret = pthread_attr_setschedpolicy(&attr, policy);
    if(ret != 0){
        fprintf(stderr, "main: setschedpolicy: %s\n", strerror(ret));
        pthread_attr_destroy(&attr);
        return ret;
    }

    param.sched_priority = priority;
    ret = pthread_attr_setschedparam(&attr, &param);
    if(ret != 0){
        fprintf(stderr, "main: setschedparam: %s\n", strerror(ret));
        pthread_attr_destroy(&attr);
        return ret;
    }

    // With mlockall(MCL_FUTURE) the whole stack is locked in RAM when the thread
    // is created, so a smaller stack makes pthread_create faster
    ret = pthread_attr_setstacksize(&attr, THREAD_STACK_SIZE);
    if(ret != 0){
        fprintf(stderr, "main: setstacksize: %s\n", strerror(ret));
        pthread_attr_destroy(&attr);
        return ret;
    }

    ret = pthread_create(thread, &attr, start_routine, arg);
    pthread_attr_destroy(&attr);

    if(ret != 0){
        fprintf(stderr, "main: pthread_create: %s\n", strerror(ret));
    }
    return ret;
}

int init_sem(sem_t *sem, unsigned int value, const char *name){
    if(sem_init(sem, 0, value) == -1){
        fprintf(stderr, "main: sem_init %s: %s\n", name, strerror(errno));
        return -1;
    }
    return 0;
}

// One line per task: activations, deadline misses (response > period) and the
// maximum of each measurement. The full data is in <file_name>_timing_<task>.dat
void print_timing_summary(struct timing_log *timings[], const int64_t periods_ns[], int num_tasks){
    printf("\n%-12s %6s %7s %14s %12s %13s\n", "task", "count", "misses", "max_latency_us", "max_comp_us", "max_resp_us");
    for(int i = 0; i < num_tasks; i++){
        int64_t max_latency = 0;
        int64_t max_comp = 0;
        int64_t max_resp = 0;
        int misses = 0;
        for(int k = 0; k < timings[i]->count; k++){
            struct timing_record *rec = &timings[i]->rec[k];
            if(rec->latency_ns > max_latency) max_latency = rec->latency_ns;
            if(rec->comp_ns > max_comp) max_comp = rec->comp_ns;
            if(rec->resp_ns > max_resp) max_resp = rec->resp_ns;
            if(rec->resp_ns > periods_ns[i]) misses++;
        }
        printf("%-12s %6d %7d %14.1f %12.1f %13.1f\n", timings[i]->task_name, timings[i]->count, misses,
               max_latency / 1000.0, max_comp / 1000.0, max_resp / 1000.0);
    }
}

int main(int argc, char *argv[]){

    if(argc < 2){
        fprintf(stderr, "usage: %s <output_prefix>   (example: sudo ./main noload)\n", argv[0]);
        return 1;
    }

    if(mlockall(MCL_CURRENT | MCL_FUTURE) == -1){
        perror("main: mlockall");
        return 1;
    }

    // ****************************** Critical sections ******************************
    // static: the log queue alone has 2500 records, better outside the stack
    static struct critical_u cs_u;
    static struct critical_torque cs_torque;
    static struct critical_v_cmd_1 cs_v_cmd_1;
    static struct critical_v_cmd_2 cs_v_cmd_2;
    static struct critical_u_r cs_u_r;
    static struct critical_x cs_x;
    static struct critical_x_r cs_x_r;
    static struct critical_x_bar cs_x_bar;
    static struct critical_polar cs_polar;
    static struct critical_buffer cs_buffer;
    static struct critical_display cs_display;
    static struct critical_end cs_end;

    if(init_sem(&cs_u.sem_variable_u, 1, "cs_u") == -1) return 1;
    if(init_sem(&cs_torque.sem_torque, 1, "cs_torque") == -1) return 1;
    if(init_sem(&cs_v_cmd_1.sem_v_cmd_1, 1, "cs_v_cmd_1") == -1) return 1;
    if(init_sem(&cs_v_cmd_2.sem_v_cmd_2, 1, "cs_v_cmd_2") == -1) return 1;
    if(init_sem(&cs_u_r.sem_u_r, 1, "cs_u_r") == -1) return 1;
    if(init_sem(&cs_x.sem_x, 1, "cs_x") == -1) return 1;
    if(init_sem(&cs_x_r.sem_x_r, 1, "cs_x_r") == -1) return 1;
    if(init_sem(&cs_x_bar.sem_x_bar, 1, "cs_x_bar") == -1) return 1;
    if(init_sem(&cs_polar.sem_polar, 1, "cs_polar") == -1) return 1;
    if(init_sem(&cs_buffer.sem_buffer, 1, "sem_buffer") == -1) return 1;
    if(init_sem(&cs_buffer.can_send, BUFFER_SIZE - 1, "can_send") == -1) return 1;
    if(init_sem(&cs_buffer.can_save, 0, "can_save") == -1) return 1;
    if(init_sem(&cs_display.sem_display, 1, "sem_display") == -1) return 1;
    if(init_sem(&cs_end.sem_end, 1, "sem_end") == -1) return 1;

    // ******************************** Initial values ********************************
    // u = tau = v = u_r = 0 (the robot starts stopped)
    // x(0) = [0 1 0] and x_r(0) = [5/pi 0 0], so (f) already has valid values
    // in its first activation, even if (b) or (i) did not run yet
    cs_x.x[0] = 0.0;
    cs_x.x[1] = 1.0;
    cs_x.x[2] = 0.0;
    cs_x_r.x_r[0] = 5.0 / M_PI;
    cs_x_r.x_r[1] = 0.0;
    cs_x_r.x_r[2] = 0.0;
    cs_display.y[0] = cs_x.x[0];
    cs_display.y[1] = cs_x.x[1];
    cs_display.y[2] = cs_x.x[2];
    cs_display.x_r[0] = cs_x_r.x_r[0];
    cs_display.x_r[1] = cs_x_r.x_r[1];
    cs_display.x_r[2] = cs_x_r.x_r[2];
    buffer_init(&cs_buffer.buf);

    // ******************************** Data of each task ******************************
    Gen_u data_gen_u = {0};
    data_gen_u.cs_u = &cs_u;
    data_gen_u.cs_torque = &cs_torque;
    data_gen_u.cs_end = &cs_end;

    Kinematics data_kin = {0};
    data_kin.cs_u = &cs_u;
    data_kin.cs_x = &cs_x;
    data_kin.cs_buffer = &cs_buffer;
    data_kin.cs_end = &cs_end;

    Torque data_torque = {0};
    data_torque.cs_torque = &cs_torque;
    data_torque.cs_u = &cs_u;
    data_torque.cs_v_cmd_1 = &cs_v_cmd_1;
    data_torque.cs_v_cmd_2 = &cs_v_cmd_2;
    data_torque.cs_end = &cs_end;

    V_cmd_1 data_v_cmd_1 = {0};
    data_v_cmd_1.cs_u = &cs_u;
    data_v_cmd_1.cs_u_r = &cs_u_r;
    data_v_cmd_1.cs_v_cmd_1 = &cs_v_cmd_1;
    data_v_cmd_1.cs_end = &cs_end;

    V_cmd_2 data_v_cmd_2 = {0};
    data_v_cmd_2.cs_u = &cs_u;
    data_v_cmd_2.cs_u_r = &cs_u_r;
    data_v_cmd_2.cs_v_cmd_2 = &cs_v_cmd_2;
    data_v_cmd_2.cs_end = &cs_end;

    X_bar data_x_bar = {0};
    data_x_bar.cs_x = &cs_x;
    data_x_bar.cs_x_r = &cs_x_r;
    data_x_bar.cs_x_bar = &cs_x_bar;
    data_x_bar.cs_end = &cs_end;

    Polar data_polar = {0};
    data_polar.cs_x_bar = &cs_x_bar;
    data_polar.cs_polar = &cs_polar;
    data_polar.cs_end = &cs_end;

    Gen_u_r data_u_r = {0};
    data_u_r.cs_polar = &cs_polar;
    data_u_r.cs_u_r = &cs_u_r;
    data_u_r.cs_end = &cs_end;

    X_r data_x_r = {0};
    data_x_r.cs_x_r = &cs_x_r;
    data_x_r.cs_buffer = &cs_buffer;
    data_x_r.cs_end = &cs_end;

    Logger data_logger = {0};
    data_logger.cs_buffer = &cs_buffer;
    data_logger.cs_display = &cs_display;
    data_logger.file_name = argv[1];

    Display data_display = {0};
    data_display.cs_display = &cs_display;

    // ************************* Timing arrays (before the threads) *********************
    // Same order as the priorities, from the highest to the lowest
    struct timing_log *timings[NUM_TASKS_TIMING] = {
        &data_gen_u.timing, &data_torque.timing, &data_v_cmd_1.timing, &data_v_cmd_2.timing,
        &data_kin.timing, &data_x_bar.timing, &data_polar.timing, &data_u_r.timing, &data_x_r.timing
    };
    const char *task_names[NUM_TASKS_TIMING] = {
        "a_dynamics", "c_torque", "d_v_cmd_1", "e_v_cmd_2",
        "b_kinematics", "f_x_bar", "g_polar", "h_u_r", "i_x_r"
    };
    const int64_t periods_ns[NUM_TASKS_TIMING] = {
        T_DYN_NS, T_TORQUE_NS, T_PI_NS, T_PI_NS,
        T_KIN_NS, T_X_BAR_NS, T_POLAR_NS, T_U_R_NS, T_X_R_NS
    };
    for(int i = 0; i < NUM_TASKS_TIMING; i++){
        if(timing_init(timings[i], task_names[i], periods_ns[i]) == -1){
            perror("main: timing_init");
            return 1;
        }
    }

    // ******************************** Synchronous release ****************************
    // t0 is in the future: every thread sleeps until t0, so all of them start
    // together, even the ones created last
    struct timespec timer_init;
    if(clock_gettime(CLOCK_MONOTONIC, &timer_init) == -1){
        perror("main: clock_gettime");
        return 1;
    }
    timespec_add_ns(&timer_init, START_OFFSET_NS);

    data_gen_u.timer_init = timer_init;
    data_kin.timer_init = timer_init;
    data_torque.timer_init = timer_init;
    data_v_cmd_1.timer_init = timer_init;
    data_v_cmd_2.timer_init = timer_init;
    data_x_bar.timer_init = timer_init;
    data_polar.timer_init = timer_init;
    data_u_r.timer_init = timer_init;
    data_x_r.timer_init = timer_init;

    // ************************************ Threads ************************************
    pthread_t t_new_gen_u;
    pthread_t t_kinematics;
    pthread_t t_gen_torque;
    pthread_t t_v_cmd_1;
    pthread_t t_v_cmd_2;
    pthread_t t_x_bar;
    pthread_t t_polar;
    pthread_t t_u_r;
    pthread_t t_x_r;
    pthread_t t_logger;
    pthread_t t_display;

    if(create_threads(&t_new_gen_u, new_gen_u, &data_gen_u, SCHED_FIFO, PRIO_DYN) != 0) return 1;
    if(create_threads(&t_gen_torque, gen_torque, &data_torque, SCHED_FIFO, PRIO_TORQUE) != 0) return 1;
    if(create_threads(&t_v_cmd_1, gen_v_cmd_1, &data_v_cmd_1, SCHED_FIFO, PRIO_PI) != 0) return 1;
    if(create_threads(&t_v_cmd_2, gen_v_cmd_2, &data_v_cmd_2, SCHED_FIFO, PRIO_PI) != 0) return 1;
    if(create_threads(&t_kinematics, kinematics, &data_kin, SCHED_FIFO, PRIO_KIN) != 0) return 1;
    if(create_threads(&t_x_bar, gen_x_bar, &data_x_bar, SCHED_FIFO, PRIO_X_BAR) != 0) return 1;
    if(create_threads(&t_polar, gen_polar, &data_polar, SCHED_FIFO, PRIO_POLAR) != 0) return 1;
    if(create_threads(&t_u_r, gen_u_r, &data_u_r, SCHED_FIFO, PRIO_U_R) != 0) return 1;
    if(create_threads(&t_x_r, gen_x_r, &data_x_r, SCHED_FIFO, PRIO_X_R) != 0) return 1;
    if(create_threads(&t_logger, logger, &data_logger, SCHED_OTHER, 0) != 0) return 1;
    if(create_threads(&t_display, display, &data_display, SCHED_OTHER, 0) != 0) return 1;

    // Check that t0 was still in the future after creating every thread
    struct timespec timer_created;
    if(clock_gettime(CLOCK_MONOTONIC, &timer_created) == -1){
        perror("main: clock_gettime");
        return 1;
    }
    if(timespec_to_ns(timer_created) >= timespec_to_ns(timer_init)){
        fprintf(stderr, "main: the threads were created after t0, increase START_OFFSET_NS\n");
    }

    // ************************************** Join *************************************
    pthread_t rt_threads[NUM_RT_TASKS] = {
        t_new_gen_u, t_gen_torque, t_v_cmd_1, t_v_cmd_2, t_kinematics, t_x_bar, t_polar, t_u_r, t_x_r
    };
    int result = 0;
    for(int i = 0; i < NUM_RT_TASKS; i++){
        void *return_task;
        int ret_join = pthread_join(rt_threads[i], &return_task);
        if(ret_join != 0){
            fprintf(stderr, "main: pthread_join %s: %s\n", task_names[i], strerror(ret_join));
            result = 1;
        }
        else if((int)(intptr_t)return_task != 0){
            fprintf(stderr, "main: %s returned error %d\n", task_names[i], (int)(intptr_t)return_task);
            result = 1;
        }
    }

    if(cs_end.num_threads_finished != NUM_RT_TASKS){
        fprintf(stderr, "main: only %d of %d real-time tasks finished their loop\n",
                cs_end.num_threads_finished, NUM_RT_TASKS);
        result = 1;
    }

    // All real-time tasks finished: one extra item token wakes the logger up
    // with an empty queue, which is its end condition
    if(sem_post(&cs_buffer.can_save) < 0){
        perror("main: sem_post can_save");
        return 1;
    }

    void *return_logger;
    void *return_display;
    pthread_join(t_logger, &return_logger);
    pthread_join(t_display, &return_display);
    if((int)(intptr_t)return_logger != 0){
        fprintf(stderr, "main: logger returned error %d\n", (int)(intptr_t)return_logger);
        result = 1;
    }
    if((int)(intptr_t)return_display != 0){
        fprintf(stderr, "main: display returned error %d\n", (int)(intptr_t)return_display);
        result = 1;
    }

    // ********************************** Timing files *********************************
    print_timing_summary(timings, periods_ns, NUM_TASKS_TIMING);
    for(int i = 0; i < NUM_TASKS_TIMING; i++){
        if(timing_save(timings[i], argv[1]) == -1){
            result = 1;
        }
        timing_free(timings[i]);
    }

    sem_destroy(&cs_u.sem_variable_u);
    sem_destroy(&cs_torque.sem_torque);
    sem_destroy(&cs_v_cmd_1.sem_v_cmd_1);
    sem_destroy(&cs_v_cmd_2.sem_v_cmd_2);
    sem_destroy(&cs_u_r.sem_u_r);
    sem_destroy(&cs_x.sem_x);
    sem_destroy(&cs_x_r.sem_x_r);
    sem_destroy(&cs_x_bar.sem_x_bar);
    sem_destroy(&cs_polar.sem_polar);
    sem_destroy(&cs_buffer.sem_buffer);
    sem_destroy(&cs_buffer.can_send);
    sem_destroy(&cs_buffer.can_save);
    sem_destroy(&cs_display.sem_display);
    sem_destroy(&cs_end.sem_end);

    return result;
}
