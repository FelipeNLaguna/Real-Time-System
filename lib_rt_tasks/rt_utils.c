#include <errno.h>
#include "rt_tasks.h"

// sem_wait that tries again after EINTR (same loop used in the labs).
// Returns 0 on success, -1 on error (errno is set by sem_wait).
int sem_wait_retry(sem_t *sem){
    int ret_wait;
    while(((ret_wait = sem_wait(sem)) == -1) && errno == EINTR){
        // try again after EINTR
    }
    return ret_wait;
}

// Enter a critical section with the Immediate Ceiling Priority Protocol (ICPP):
// first the thread is raised to SCHED_FIFO with the ceiling priority, then it
// takes the semaphore. The old scheduling is kept in old_sched for cs_exit.
// A thread that already runs at the ceiling (or above) is not changed.
// Returns 0 on success, -1 on error (errno is set).
int cs_enter(sem_t *sem, int ceiling, struct sched_backup *old_sched){
    int ret;
    struct sched_param ceiling_param;

    ret = pthread_getschedparam(pthread_self(), &old_sched->policy, &old_sched->param);
    if(ret != 0){
        errno = ret;
        return -1;
    }

    old_sched->raised = 0;
    if((old_sched->policy != SCHED_FIFO) || (old_sched->param.sched_priority < ceiling)){
        ceiling_param.sched_priority = ceiling;
        ret = pthread_setschedparam(pthread_self(), SCHED_FIFO, &ceiling_param);
        if(ret != 0){
            errno = ret;
            return -1;
        }
        old_sched->raised = 1;
    }

    if(sem_wait_retry(sem) == -1){
        int err_wait = errno;
        if(old_sched->raised){
            pthread_setschedparam(pthread_self(), old_sched->policy, &old_sched->param);
        }
        errno = err_wait;
        return -1;
    }
    return 0;
}

// Leave a critical section entered with cs_enter: first release the semaphore,
// then go back to the old scheduling. When the priority is lowered, Linux puts the
// thread at the head of the queue of its own priority (sched(7)).
// Returns 0 on success, -1 on error (errno is set).
int cs_exit(sem_t *sem, const struct sched_backup *old_sched){
    int ret;

    if(sem_post(sem) < 0){
        return -1;
    }
    if(old_sched->raised){
        ret = pthread_setschedparam(pthread_self(), old_sched->policy, &old_sched->param);
        if(ret != 0){
            errno = ret;
            return -1;
        }
    }
    return 0;
}

// Sleep until the absolute time next_activation (CLOCK_MONOTONIC).
// Returns 0 on success or the error number of clock_nanosleep.
int sleep_until(const struct timespec *next_activation){
    int ret_clk_n;
    ret_clk_n = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, next_activation, NULL);
    while(ret_clk_n == EINTR){
        ret_clk_n = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, next_activation, NULL);
    }
    return ret_clk_n;
}

// Called by every real-time task after its loop.
// Returns 0 on success, -1 on error (errno is set).
int finish_task(struct critical_end *cs_end){
    struct sched_backup old_sched;
// ***********************************Critical********************************************************
    if(cs_enter(&cs_end->sem_end, CEIL_END, &old_sched) == -1){
        return -1;
    }
    cs_end->num_threads_finished = cs_end->num_threads_finished + 1;
    if(cs_exit(&cs_end->sem_end, &old_sched) == -1){
        return -1;
    }
// ****************************************************************************************************
    return 0;
}
