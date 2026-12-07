#ifndef RT_TASKS_H
#define RT_TASKS_H

#include <time.h>
#include <stdint.h>
#include <semaphore.h>
#include <pthread.h>
#include <sched.h>
#include "buffer.h"

// ************************************ Time ***************************************
#define BILLION 1000000000
#define DURATION_NS 20000000000LL   // 20 s of simulation
#define START_OFFSET_NS 500000000L  // t0 = now + 500 ms (synchronous release)
#define CHANGE_REF_NS 10000000000LL // the reference changes direction at t = 10 s

// Periods of each task (letters follow the project statement)
#define T_DYN_NS     1000000   // (a) dynamics
#define T_KIN_NS     10000000  // (b) kinematics
#define T_TORQUE_NS  1000000   // (c) linearization
#define T_PI_NS      2000000   // (d) and (e) PI controllers
#define T_X_BAR_NS   10000000  // (f) coordinate transformation
#define T_POLAR_NS   10000000  // (g) polar coordinates
#define T_U_R_NS     10000000  // (h) pose controller
#define T_X_R_NS     50000000  // (i) reference
#define T_DISPLAY_NS 200000000 // (j) display (not real time)

// ********************************* Priorities ************************************
// Rate Monotonic: 1 ms > 2 ms > 10 ms > 50 ms.
// Ties are broken by the data flow: (a) -> (c) and (b) -> (f) -> (g) -> (h).
#define PRIO_DYN     90 // (a)
#define PRIO_TORQUE  85 // (c)
#define PRIO_PI      80 // (d) and (e)
#define PRIO_KIN     75 // (b)
#define PRIO_X_BAR   70 // (f)
#define PRIO_POLAR   65 // (g)
#define PRIO_U_R     60 // (h)
#define PRIO_X_R     55 // (i)

#define NUM_RT_TASKS 9

// ********************** Priority ceilings (ICPP) ***********************************
// Immediate Ceiling Priority Protocol: the ceiling of a semaphore is the highest
// priority among the tasks that use it. A task that enters the critical section is
// raised to the ceiling, so no other user of the same semaphore can preempt it
// there. With one core this bounds the blocking to one critical section; with
// several cores the semaphore is still what guarantees the mutual exclusion.
#define CEIL_U       PRIO_DYN     // (a), (b), (c), (d), (e)
#define CEIL_TORQUE  PRIO_DYN     // (a), (c)
#define CEIL_V_CMD_1 PRIO_TORQUE  // (c), (d)
#define CEIL_V_CMD_2 PRIO_TORQUE  // (c), (e)
#define CEIL_U_R     PRIO_PI      // (d), (e), (h)
#define CEIL_X       PRIO_KIN     // (b), (f)
#define CEIL_X_R     PRIO_X_BAR   // (f), (i)
#define CEIL_X_BAR   PRIO_X_BAR   // (f), (g)
#define CEIL_POLAR   PRIO_POLAR   // (g), (h)
#define CEIL_BUFFER  PRIO_KIN     // (b), (i), logger (SCHED_OTHER, raised to SCHED_FIFO)
#define CEIL_END     PRIO_DYN     // all real-time tasks, once at the end
// sem_display is used only by the logger and the display (both SCHED_OTHER):
// no real-time task can be blocked by it, so it has no ceiling.

// Names used in the log queue
#define TASK_KIN 'b'
#define TASK_X_R 'i'

// ********************************* Controllers ***********************************
#define KP 184
#define KI 8464
#define GAMMA_1 10.0
#define GAMMA_2 1.0
#define LAMBDA_2 0.1
#define LAMBDA_3 0.1

static const double T_DYN_S = (double)T_DYN_NS / BILLION;
static const double T_KIN_S = (double)T_KIN_NS / BILLION;
static const double T_PI_S = (double)T_PI_NS / BILLION;
static const double T_X_R_S = (double)T_X_R_NS / BILLION;

// Matrix F of u' = f(u) + F tau, eq. (2)
static const double F_MAT[2][2] = {
    {17.7807, 17.7807},
    {-14.3839, 14.3839}
};

// ************************** Timing measurements ***********************************
// One record per activation. Saved by main after the real-time loop (strategy A).
struct timing_record{
    int64_t latency_ns; // start of the activation - release time (CLOCK_MONOTONIC)
    int64_t comp_ns;    // CPU time used by the activation (CLOCK_THREAD_CPUTIME_ID)
    int64_t resp_ns;    // end of the activation - release time (CLOCK_MONOTONIC)
};

struct timing_log{
    const char *task_name;
    struct timing_record *rec; // preallocated by main before the threads start
    int size;
    int count;
};

// *********************** Critical sections (cs) ***********************************
struct critical_u{ // (a) -> (b), (c), (d), (e)
    sem_t sem_variable_u;
    double u_rt[2];
};
struct critical_torque{ // (c) -> (a)
    sem_t sem_torque;
    double torque[2];
};
struct critical_v_cmd_1{ // (d) -> (c)
    sem_t sem_v_cmd_1;
    double v_cmd_1;
};
struct critical_v_cmd_2{ // (e) -> (c)
    sem_t sem_v_cmd_2;
    double v_cmd_2;
};
struct critical_u_r{ // (h) -> (d), (e)
    sem_t sem_u_r;
    double u_r[2];
};
struct critical_x{ // (b) -> (f)
    sem_t sem_x;
    double x[3];
};
struct critical_x_r{ // (i) -> (f)
    sem_t sem_x_r;
    double x_r[3];
};
struct critical_x_bar{ // (f) -> (g)
    sem_t sem_x_bar;
    double x_bar[3];
};
struct critical_polar{ // (g) -> (h). e, psi and alpha are written together
    sem_t sem_polar;
    double e;
    double psi;
    double alpha;
};
struct critical_buffer{ // (b), (i) -> logger
    sem_t sem_buffer;
    sem_t can_send; // exist at least one empty slot
    sem_t can_save; // exist at least one item in the buffer
    Buffer buf;
};
struct critical_display{ // logger -> display (both not real time)
    sem_t sem_display;
    int64_t time_us;
    double y[3];
    double x_r[3];
    int logger_finished;
};
struct critical_end{ // number of real-time tasks that finished
    sem_t sem_end;
    int num_threads_finished;
};

// ****************************** Data of each task *********************************
typedef struct{ // (a)
    struct critical_u *cs_u;
    struct critical_torque *cs_torque;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}Gen_u;

typedef struct{ // (b)
    struct critical_u *cs_u;
    struct critical_x *cs_x;
    struct critical_buffer *cs_buffer;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}Kinematics;

typedef struct{ // (c)
    struct critical_torque *cs_torque; // critical section = cs
    struct critical_u *cs_u;
    struct critical_v_cmd_1 *cs_v_cmd_1;
    struct critical_v_cmd_2 *cs_v_cmd_2;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}Torque;

typedef struct{ // (d)
    struct critical_u *cs_u;
    struct critical_u_r *cs_u_r;
    struct critical_v_cmd_1 *cs_v_cmd_1;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}V_cmd_1;

typedef struct{ // (e)
    struct critical_u *cs_u;
    struct critical_u_r *cs_u_r;
    struct critical_v_cmd_2 *cs_v_cmd_2;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}V_cmd_2;

typedef struct{ // (f)
    struct critical_x *cs_x;
    struct critical_x_r *cs_x_r;
    struct critical_x_bar *cs_x_bar;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}X_bar;

typedef struct{ // (g)
    struct critical_x_bar *cs_x_bar;
    struct critical_polar *cs_polar;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}Polar;

typedef struct{ // (h)
    struct critical_polar *cs_polar;
    struct critical_u_r *cs_u_r;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}Gen_u_r;

typedef struct{ // (i)
    struct critical_x_r *cs_x_r;
    struct critical_buffer *cs_buffer;
    struct timespec timer_init;
    struct critical_end *cs_end;
    struct timing_log timing;
}X_r;

typedef struct{ // (j) logger
    struct critical_buffer *cs_buffer;
    struct critical_display *cs_display;
    const char *file_name;
}Logger;

typedef struct{ // (j) display
    struct critical_display *cs_display;
}Display;

// ********************************** Tasks *****************************************
extern void *new_gen_u(void *data_t_u);           // (a)
extern void *kinematics(void *data_t_kin);        // (b)
extern void *gen_torque(void *data_t_torque);     // (c)
extern void *gen_v_cmd_1(void *data_t_v_cmd_1);   // (d)
extern void *gen_v_cmd_2(void *data_t_v_cmd_2);   // (e)
extern void *gen_x_bar(void *data_t_x_bar);       // (f)
extern void *gen_polar(void *data_t_polar);       // (g)
extern void *gen_u_r(void *data_t_u_r);           // (h)
extern void *gen_x_r(void *data_t_x_r);           // (i)
extern void *logger(void *data_t_logger);         // (j)
extern void *display(void *data_t_display);       // (j)

// ********************************* Helpers ****************************************
// Scheduling of the thread before cs_enter, restored by cs_exit
struct sched_backup{
    int policy;
    struct sched_param param;
    int raised; // 1 if cs_enter changed the scheduling of the thread
};
extern int64_t timespec_to_ns(struct timespec timer);
extern void timespec_add_ns(struct timespec *timer, long period_nsec);

extern int sem_wait_retry(sem_t *sem);
extern int cs_enter(sem_t *sem, int ceiling, struct sched_backup *old_sched);
extern int cs_exit(sem_t *sem, const struct sched_backup *old_sched);
extern int sleep_until(const struct timespec *next_activation);
extern int finish_task(struct critical_end *cs_end);

extern int timing_init(struct timing_log *timing, const char *task_name, int64_t period_ns);
extern int timing_start(struct timespec *start_mono, struct timespec *start_cpu);
extern int timing_stop(struct timing_log *timing, int64_t release_ns,
                       const struct timespec *start_mono, const struct timespec *start_cpu);
extern int timing_save(const struct timing_log *timing, const char *file_name);
extern void timing_free(struct timing_log *timing);

#endif
