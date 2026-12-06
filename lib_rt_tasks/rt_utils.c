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
// ***********************************Critical********************************************************
    if(sem_wait_retry(&cs_end->sem_end) == -1){
        return -1;
    }
    cs_end->num_threads_finished = cs_end->num_threads_finished + 1;
    if(sem_post(&cs_end->sem_end) < 0){
        return -1;
    }
// ****************************************************************************************************
    return 0;
}
