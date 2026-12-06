#ifndef RT_TASKS_H
#define RT_TASKS_H

#include <time.h>
#include <stdint.h>
#include <semaphore.h>
#include "buffer.h"

#define DT 0.03
#define DURATION_NS 20000000000LL
#define BILLION 1000000000
#define T_SIM_NS 30000000
#define T_SAMPLING_NS 50000000
#define T_GEN_U_NS 50000000
#define T_PI_NS 2000000
#define CHANGE_U_NS 10000000000
#define T_TORQUE_NS  1000000
#define T_DYN_NS     1000000
#define PRIO_SIM 90
#define PRIO_SAMPLING 70
#define PRIO_GEN_U 80
#define TASK_SIM 's'
#define TASK_SAMPLING 'y'
#define TASK_GEN_U 'u'
#define KP 184
#define KI 8464


struct data_tasks{
    struct timespec timer_init;
    struct log_record log_thread;
    Buffer buf;
    sem_t sem_variable_y;
    sem_t sem_variable_u;
    sem_t sem_buffer;
    sem_t can_send; // exist at least one empty slot
    sem_t can_save; // exist at least one item in the buffer
    sem_t sem_end;
    double u_rt[2];
    double y_rt[3];
    const char *file_name;
    int num_threads_finished;
};

struct critical_u{
    sem_t sem_variable_u;
    double u_rt[2]; 
};
struct critical_y{
    sem_t sem_variable_y;
    double y_rt[3];
};
struct critical_end{ // struct of num_threads_finished
    sem_t sem_end;
    int num_threads_finished;
};
struct critical_buffer{
    sem_t sem_buffer;
    sem_t can_send;
    sem_t can_save;
    Buffer buf;
};
struct critical_torque{
    sem_t sem_torque;
    double torque[2];
};
struct critical_v_cmd_1{ // represents the critical section of v1
    sem_t sem_v_cmd_1;
    double v_cmd_1; 
};
struct critical_v_cmd_2{ // represents the critical section of v2
    sem_t sem_v_cmd_2;
    double v_cmd_2; 
};
struct critical_u_r{
    sem_t sem_u_r;
    double u_r[2];
};
struct critical_fi{
    sem_t sem_fi;
    double fi;
};
struct critical_e{
    sem_t sem_e;
    double e;
};
struct critical_alpha{
    sem_t sem_alpha;
    double alpha;
};

typedef struct{
    struct critical_torque *cs_torque; // critical section = cs
    struct critical_u *cs_u;
    struct critical_v_cmd_1 *cs_v_cmd_1;
    struct critical_v_cmd_2 *cs_v_cmd_2;
    struct timespec timer_init;
    struct critical_end *cs_end;
}Torque;

typedef struct{
    struct critical_u *cs_u;
    struct critical_torque *cs_torque;
    struct timespec timer_init;
    struct log_record log_thread;
    struct critical_end *cs_end; 
}Gen_u;

typedef struct{
    struct critical_u *cs_u;
    struct critical_u_r *cs_u_r;
    struct critical_v_cmd_1 *cs_v_cmd_1;
    struct timespec timer_init;
    struct critical_end *cs_end;
}V_cmd_1;

typedef struct{
    struct critical_u *cs_u;
    struct critical_u_r *cs_u_r;
    struct critical_v_cmd_2 *cs_v_cmd_2;
    struct timespec timer_init;
    struct critical_end *cs_end;
}V_cmd_2;

typedef struct{
    struct timespec timer_init;
    struct critical_e *cs_e;
    struct critical_fi *cs_fi;
    struct critical_alpha *cs_alpha;
    struct critical_u_r *cs_u_r;
    struct critical_end *cs_end;
}Gen_u_r;

static const double T_PI_S = (double)T_PI_NS / BILLION;
static const double T_DYN_S = (double)T_DYN_NS / BILLION;

static const double F_MAT[2][2] = {
    {17.7807, 17.7807},
    {-14.3839, 14.3839}
};

extern void *simulator(void *data_tasks);
extern void *gen_u(void *data_tasks);
extern void *sampling(void *data_tasks);
extern void *logger(void *data_tasks); 
extern void *display(void *data_tasks); 
extern void *gen_torque(void *data_t_torque);
extern void *new_gen_u(void *data_t_u);
extern void *gen_v_cmd_1(void *data_t_v_cmd_1);
extern void *gen_v_cmd_2(void *data_t_v_cmd_2);
extern void *gen_u_r(void *data_t_u_r);

extern int64_t timespec_to_ns(struct timespec timer);
extern void timespec_add_ns(struct timespec *timer, long period_nsec);

#endif