#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <inttypes.h>
#include "rt_tasks.h"

// Open <file_name><suffix> for writing. Returns NULL on error.
static FILE *open_log_file(const char *file_name, const char *suffix){
    char name[128];
    int len_name;
    len_name = snprintf(name, sizeof(name), "%s%s", file_name, suffix);
    if((len_name < 0) || (len_name >= (int)sizeof(name))){
        fprintf(stderr, "logger: The file name is too long\n");
        return NULL;
    }
    FILE *file = fopen(name, "w");
    if(file == NULL){
        perror("logger: fopen");
    }
    return file;
}

// (j) Logger (not real time): takes the records from the queue and writes them to disk.
// It runs as SCHED_OTHER, but inside the queue critical section cs_enter raises it
// to SCHED_FIFO with the ceiling CEIL_BUFFER (ICPP), so a normal task (hackbench)
// cannot preempt it while (b) or (i) wait for sem_buffer.
// It also keeps the last values for the display.
// It stops when it is woken up and the queue is empty: main does one extra
// sem_post(can_save) after all real-time tasks finished.
void *logger(void *data_t_logger){

    Logger *data_logger = (Logger *)data_t_logger;
    int return_log = 0;
    struct log_record log_item;
    int ret_take;
    struct sched_backup old_sched; // scheduling before the ceiling (ICPP)

    FILE *y_file = open_log_file(data_logger->file_name, "_y.dat");
    if(y_file == NULL){
        return (void *)(intptr_t)1;
    }
    FILE *x_r_file = open_log_file(data_logger->file_name, "_x_r.dat");
    if(x_r_file == NULL){
        fclose(y_file);
        return (void *)(intptr_t)1;
    }

    while(1){

// *********************************************Critical***********************************************
        if(sem_wait_retry(&data_logger->cs_buffer->can_save) == -1){
            perror("logger: sem_wait can_save");
            return_log = 1;
            break;
        }
        if(cs_enter(&data_logger->cs_buffer->sem_buffer, CEIL_BUFFER, &old_sched) == -1){
            perror("logger: cs_enter sem_buffer");
            return_log = 1;
            break;
        }
        ret_take = buffer_take(&log_item, &data_logger->cs_buffer->buf);
        if(cs_exit(&data_logger->cs_buffer->sem_buffer, &old_sched) == -1){
            perror("logger: cs_exit sem_buffer");
            return_log = 1;
            break;
        }
        if(ret_take < 0){ // empty queue after the extra post of main: the end
            break;
        }
        if(sem_post(&data_logger->cs_buffer->can_send) < 0){
            perror("logger: sem_post can_send");
            return_log = 1;
            break;
        }
// *****************************************************************************************************

        switch(log_item.process_name){
            case TASK_KIN:
                fprintf(y_file, "%"PRId64"\t%g\t%g\t%g\t%g\t%g\n", log_item.time_us,
                        log_item.y[0], log_item.y[1], log_item.y[2], log_item.u[0], log_item.u[1]);
                break;
            case TASK_X_R:
                fprintf(x_r_file, "%"PRId64"\t%g\t%g\t%g\n", log_item.time_us,
                        log_item.y[0], log_item.y[1], log_item.y[2]);
                break;
            default:
                fprintf(stderr, "logger: received an invalid process\n");
                return_log = 1;
                break;
        }
        if(return_log != 0){
            break;
        }

// *********************************************Critical***********************************************
        if(sem_wait_retry(&data_logger->cs_display->sem_display) == -1){
            perror("logger: sem_wait sem_display");
            return_log = 1;
            break;
        }
        data_logger->cs_display->time_us = log_item.time_us;
        for(int i = 0; i < 3; i++){
            if(log_item.process_name == TASK_KIN){
                data_logger->cs_display->y[i] = log_item.y[i];
            }
            else{
                data_logger->cs_display->x_r[i] = log_item.y[i];
            }
        }
        if(sem_post(&data_logger->cs_display->sem_display) < 0){
            perror("logger: sem_post sem_display");
            return_log = 1;
            break;
        }
// *****************************************************************************************************
    }

// *********************************************Critical***********************************************
    // tell the display that there is nothing more to show
    if(sem_wait_retry(&data_logger->cs_display->sem_display) == -1){
        perror("logger: sem_wait sem_display");
        return_log = 1;
    }
    else{
        data_logger->cs_display->logger_finished = 1;
        if(sem_post(&data_logger->cs_display->sem_display) < 0){
            perror("logger: sem_post sem_display");
            return_log = 1;
        }
    }
// *****************************************************************************************************

    if(fclose(y_file) == EOF){
        perror("logger: fclose y");
        return_log = 1;
    }
    if(fclose(x_r_file) == EOF){
        perror("logger: fclose x_r");
        return_log = 1;
    }
    return (void *)(intptr_t)return_log;
}
