#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "rt_tasks.h"

// (j) Display (not real time): every 200 ms shows the time, the pose of the
// robot y = [x_c y_c theta] and the reference x_r. It reads only the values kept
// by the logger, so it never waits for a semaphore of a real-time task.
void *display(void *data_t_display){

    Display *data_display = (Display *)data_t_display;
    int64_t time_display_us;
    double y[3];
    double x_r[3];
    int logger_finished = 0;
    int result_display = 0;
    int ret_clk_ns;
    struct timespec sleep_time_display;
    sleep_time_display.tv_sec = 0;
    sleep_time_display.tv_nsec = T_DISPLAY_NS;

    while(logger_finished == 0){

// *********************************Critical***********************************************
        if(sem_wait_retry(&data_display->cs_display->sem_display) == -1){
            perror("display: sem_wait sem_display");
            result_display = 1;
            return (void *)(intptr_t)result_display;
        }
        time_display_us = data_display->cs_display->time_us;
        for(int i = 0; i < 3; i++){
            y[i] = data_display->cs_display->y[i];
            x_r[i] = data_display->cs_display->x_r[i];
        }
        logger_finished = data_display->cs_display->logger_finished;
        if(sem_post(&data_display->cs_display->sem_display) < 0){
            perror("display: sem_post sem_display");
            result_display = 1;
            return (void *)(intptr_t)result_display;
        }
// *******************************************************************************************

        printf("t = %6.2f s\t", time_display_us / 1e6);
        printf("y = (%7.3f, %7.3f, %7.3f)\t", y[0], y[1], y[2]);
        printf("x_r = (%7.3f, %7.3f, %7.3f)\n", x_r[0], x_r[1], x_r[2]);
        fflush(stdout);

        ret_clk_ns = clock_nanosleep(CLOCK_MONOTONIC, 0, &sleep_time_display, NULL);
        while(ret_clk_ns == EINTR){
            ret_clk_ns = clock_nanosleep(CLOCK_MONOTONIC, 0, &sleep_time_display, NULL);
        }
        if(ret_clk_ns > 0){
            fprintf(stderr, "display: clock_nanosleep: %s\n", strerror(ret_clk_ns));
            result_display = 1;
            return (void *)(intptr_t)result_display;
        }
    }

    return (void *)(intptr_t)result_display;
}
